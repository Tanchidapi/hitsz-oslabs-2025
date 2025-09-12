b proc.c:433
c
p cpus[$tp]->proc->name
delete
b trap.c:55
c
n
p cpus[$tp]->proc->name
da