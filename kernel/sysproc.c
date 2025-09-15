#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "date.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"

uint64 sys_exit(void) {
  int n;
  if (argint(0, &n) < 0) return -1;
  exit(n);
  return 0;  // not reached
}

uint64 sys_getpid(void) { return myproc()->pid; }

uint64 sys_fork(void) { return fork(); }

uint64 sys_wait(void) {
  uint64 p;
  int flag;
  if (argaddr(0, &p) < 0) return -1;
  if (argint(1, &flag) < 0) return -1;
  return wait(p, flag);
}

uint64 sys_sbrk(void) {
  int addr;
  int n;

  if (argint(0, &n) < 0) return -1;
  addr = myproc()->sz;
  if (growproc(n) < 0) return -1;
  return addr;
}

uint64 sys_sleep(void) {
  int n;
  uint ticks0;

  if (argint(0, &n) < 0) return -1;
  acquire(&tickslock);
  ticks0 = ticks;
  while (ticks - ticks0 < n) {
    if (myproc()->killed) {
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64 sys_kill(void) {
  int pid;

  if (argint(0, &pid) < 0) return -1;
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64 sys_uptime(void) {
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64 sys_rename(void) {
  char name[16];
  int len = argstr(0, name, MAXPATH);
  if (len < 0) {
    return -1;
  }
  struct proc *p = myproc();
  memmove(p->name, name, len);
  p->name[len] = '\0';
  return 0;
}

uint64 sys_yield(void) {
  struct proc *p = myproc();
  acquire(&p -> lock);
  uint64 start_addr = (uint64)&(p->context.ra), 
  end_addr = (uint64)&(p->context.s11) + 8;
  printf("Save the context of the process to the memory region from address %p to %p\n", 
    start_addr, end_addr);
  
  uint64 c_pc = p -> trapframe -> epc;
  int c_pid = p -> pid;
  printf("Current running process pid is %d and user pc is %p\n", c_pid, c_pc);
  
  
  release(&p -> lock);
  struct proc *np;

  int found = 0;
  int cnt = 0;
  for (np = &proc[c_pid]; cnt < NPROC - 1; cnt++) {
    
    if(np < &proc[NPROC])
      np++;
    else np = proc;
    
    if (np->state == RUNNABLE) {
      acquire(&np->lock);      

      int n_pid = np -> pid;
      uint64 n_pc = np -> trapframe -> epc;
      printf("Next runnable process pid is %d and user pc is %p\n", n_pid, n_pc);
      release(&np->lock);

      yield();
      found = 1;
    }

    if(found) return 0;
  }
  return -1;
}