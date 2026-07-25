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

#define NBUCKET 13 // 哈希桶数量

struct {
  struct spinlock lock;
  struct buf buf[NBUF];

  // Linked list of all buffers, through prev/next.
  // Sorted by how recently the buffer was used.
  // head.next is most recent, head.prev is least.
  // struct buf head;

  // 13 把锁和 13 个哈希桶的链表头
  struct spinlock locks[NBUCKET];
  struct buf buckets[NBUCKET];
} bcache;

void
binit(void)
{
  struct buf *b;
  int i;

  initlock(&bcache.lock, "bcache"); 

  // 初始化 13 把桶锁和 13 个链表头
  for(i = 0; i < NBUCKET; i++) {
    initlock(&bcache.locks[i], "bcache_bucket");
    bcache.buckets[i].prev = &bcache.buckets[i];
    bcache.buckets[i].next = &bcache.buckets[i];
  }

  // 将所有 30 个 buffer 初始状态下全部挂到 0 号桶里
  for(b = bcache.buf; b < bcache.buf + NBUF; b++){
    b->next = bcache.buckets[0].next;
    b->prev = &bcache.buckets[0];
    initsleeplock(&b->lock, "buffer");
    bcache.buckets[0].next->prev = b;
    bcache.buckets[0].next = b;
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;
  int bucket = blockno % NBUCKET;

  // 要找的数据刚好在自己的哈希桶里
  acquire(&bcache.locks[bucket]);
  
  for(b = bcache.buckets[bucket].next; b != &bcache.buckets[bucket]; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.locks[bucket]);
      acquiresleep(&b->lock);
      return b; // 直接命中
    }
  }
  
  // 没找到，释放当前桶的锁
  release(&bcache.locks[bucket]);

  // 自己的桶里找不到，要去别的桶里找一个最老的缓存块
  acquire(&bcache.lock);

  // 复查
  acquire(&bcache.locks[bucket]);
  for(b = bcache.buckets[bucket].next; b != &bcache.buckets[bucket]; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.locks[bucket]);
      release(&bcache.lock); // 命中，提前解散大锁
      acquiresleep(&b->lock);
      return b;
    }
  }

  // 搜寻最老的，没人在用的块 (LRU)
  struct buf *lru_b = 0;
  int lru_bucket = -1;
  uint min_ticks = -1; // 初始化为最大值

  for(int i = 0; i < NBUCKET; i++){
    if(i != bucket) acquire(&bcache.locks[i]);

    for(b = bcache.buckets[i].next; b != &bcache.buckets[i]; b = b->next){
      if(b->refcnt == 0 && b->timestamp < min_ticks){
        min_ticks = b->timestamp;
        lru_b = b;
        lru_bucket = i;
      }
    }
    
    if(i != bucket) release(&bcache.locks[i]);
  }

  if(lru_b == 0)
    panic("bget: no buffers");

  if(lru_bucket != bucket) {
    acquire(&bcache.locks[lru_bucket]); 
    lru_b->next->prev = lru_b->prev;
    lru_b->prev->next = lru_b->next;
    release(&bcache.locks[lru_bucket]);

    lru_b->next = bcache.buckets[bucket].next;
    lru_b->prev = &bcache.buckets[bucket];
    bcache.buckets[bucket].next->prev = lru_b;
    bcache.buckets[bucket].next = lru_b;
  }

  lru_b->dev = dev;
  lru_b->blockno = blockno;
  lru_b->valid = 0;
  lru_b->refcnt = 1;

  release(&bcache.locks[bucket]);
  release(&bcache.lock);

  acquiresleep(&lru_b->lock);
  return lru_b;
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
  
  int bucket = b->blockno % NBUCKET; // 计算归属哪个桶

  releasesleep(&b->lock);

  acquire(&bcache.locks[bucket]);
  b->refcnt--;
  
  if (b->refcnt == 0) {
    // no one is waiting for it.
    // b->next->prev = b->prev;
    // b->prev->next = b->next;
    // b->next = bcache.head.next;
    // b->prev = &bcache.head;
    // bcache.head.next->prev = b;
    // bcache.head.next = b;
    b->timestamp = ticks;
  }
  
  release(&bcache.locks[bucket]);
}

void
bpin(struct buf *b) {
  int bucket = b->blockno % NBUCKET;
  acquire(&bcache.locks[bucket]);
  b->refcnt++;
  release(&bcache.locks[bucket]);
}

void
bunpin(struct buf *b) {
  int bucket = b->blockno % NBUCKET;
  acquire(&bcache.locks[bucket]);
  b->refcnt--;
  release(&bcache.locks[bucket]);
}


