// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

#define NBUCKET 13

struct {
  struct spinlock bucketlock[NBUCKET];
  struct buf buf[NBUF];

  // Linked list of all buffers, through prev/next.
  // Sorted by how recently the buffer was used.
  // head.next is most recent, head.prev is least.
  struct buf buckethead[NBUCKET];
} bcache;

void
binit(void)
{
  struct buf *b;
  int i;
  char *name[NBUCKET] = {
    "bcache_bucket0", "bcache_bucket1", "bcache_bucket2", 
    "bcache_bucket3", "bcache_bucket4", "bcache_bucket5",
    "bcache_bucket6", "bcache_bucket7", "bcache_bucket8", 
    "bcache_bucket9", "bcache_bucket10", "bcache_bucket11",
    "bcache_bucket12"
  };

  for(i = 0; i < NBUCKET; i++){
    initlock(&bcache.bucketlock[i], name[i]);
    bcache.buckethead[i].prev = &bcache.buckethead[i];
    bcache.buckethead[i].next = &bcache.buckethead[i];
  }

  // Create linked list of buffers
  // Load Balancing
  i = 0;
  for(b = bcache.buf; b < bcache.buf+NBUF; b++){
    
    b->next = bcache.buckethead[i].next;
    b->prev = &bcache.buckethead[i];

    initsleeplock(&b->lock, "buffer");
    
    bcache.buckethead[i].next->prev = b;
    bcache.buckethead[i].next = b;

    i = (i + 1) % 13;
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;

  int bucketno = blockno % NBUCKET;

  int i;

  acquire(&bcache.bucketlock[bucketno]);

  // Is the block already cached?
  for(b = bcache.buckethead[bucketno].next; b != &bcache.buckethead[bucketno]; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.bucketlock[bucketno]);
      acquiresleep(&b->lock);
      return b;
    }
  }

  // Not cached.
  // Recycle the least recently used (LRU) unused buffer.
  for(b = bcache.buckethead[bucketno].prev; b != &bcache.buckethead[bucketno]; b = b->prev){
    if(b->refcnt == 0) {
      b->dev = dev;
      b->blockno = blockno;
      b->valid = 0;
      b->refcnt = 1;
      release(&bcache.bucketlock[bucketno]);
      acquiresleep(&b->lock);
      return b;
    }
  }

  // Not enough buf
  // lend from other bucket
  int j = (bucketno + 1) % NBUCKET;
  for(i = 0; i < NBUCKET - 1; i++){
    acquire(&bcache.bucketlock[j]);

    for(b = bcache.buckethead[j].prev; b != &bcache.buckethead[j]; b = b->prev){
      if(b->refcnt == 0) {
        b->dev = dev;
        b->blockno = blockno;
        b->valid = 0;
        b->refcnt = 1;

        b->prev->next = b->next;
        b->next->prev = b->prev;

        b->next = bcache.buckethead[bucketno].next;
        b->prev = &bcache.buckethead[bucketno];
        
        bcache.buckethead[bucketno].next->prev = b;
        bcache.buckethead[bucketno].next = b;

        release(&bcache.bucketlock[j]);
        release(&bcache.bucketlock[bucketno]);
        acquiresleep(&b->lock);
        return b;
      }
    }
    release(&bcache.bucketlock[j]);
    
    j = (j + 1) % NBUCKET;
  }

  panic("bget: no buffers");
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  int bucketno = b->blockno % 13;

  acquire(&bcache.bucketlock[bucketno]);
  b->refcnt--;
  if (b->refcnt == 0) {
    // no one is waiting for it.
    b->next->prev = b->prev;
    b->prev->next = b->next;
    b->next = bcache.buckethead[bucketno].next;
    b->prev = &bcache.buckethead[bucketno];
    bcache.buckethead[bucketno].next->prev = b;
    bcache.buckethead[bucketno].next = b;
  }
  
  release(&bcache.bucketlock[bucketno]);
}

void
bpin(struct buf *b) {
  int bucketno = b->blockno % NBUCKET;

  acquire(&bcache.bucketlock[bucketno]);
  b->refcnt++;
  release(&bcache.bucketlock[bucketno]);
}

void
bunpin(struct buf *b) {
  int bucketno = b->blockno % NBUCKET;

  acquire(&bcache.bucketlock[bucketno]);
  b->refcnt--;
  release(&bcache.bucketlock[bucketno]);
}


