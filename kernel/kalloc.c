// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"
#include "kernel/param.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem[NCPU];

void
kinit()
{
  // 遍历初始化 NCPU 把锁
  for(int i = 0; i < NCPU; i++) {
    initlock(&kmem[i].lock, "kmem");
  }
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

// Free the page of physical memory pointed at by v,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  // 关中断
  push_off(); 
  
  // 获取当前 CPU 的核心编号
  int id = cpuid();

  acquire(&kmem[id].lock);
  r->next = kmem[id].freelist;
  kmem[id].freelist = r;
  release(&kmem[id].lock);

  // 开中断，允许 CPU 继续响应其他事件
  pop_off();
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  push_off(); // 关中断，防干扰
  int id = cpuid();

  // 优先从当前 CPU 的空闲链表中尝试分配内存
  acquire(&kmem[id].lock);
  r = kmem[id].freelist;
  
  if(r) {
    // 当前 CPU 资源充足，直接分配
    kmem[id].freelist = r->next;
    release(&kmem[id].lock);
  } else {
    // 当前 CPU 的空闲链表为空。注意先释放自身的锁，以避免死锁。
    release(&kmem[id].lock);

    // 遍历其他 CPU
    for(int i = 0; i < NCPU; i++) {
      if(i == id) continue;
      
      acquire(&kmem[i].lock);
      r = kmem[i].freelist;
      
      if(r) {
        kmem[i].freelist = r->next;
        release(&kmem[i].lock);
        break; 
      }
      release(&kmem[i].lock);    // 未获取到，释放当前遍历的锁，继续查找下一个
    }
  }
  
  pop_off(); // 恢复中断

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
