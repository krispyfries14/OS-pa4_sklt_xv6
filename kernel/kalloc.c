// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

char swap_bitmap[PGSIZE];

int get_free_swap_slot(void) {
  for(int i = 0; i < PGSIZE; i++) {
    if(swap_bitmap[i] != 0xFF) {
      for(int j = 0; j < 8; j++) {
        if((swap_bitmap[i] & (1 << j)) == 0) { 
          int swap_idx = (i * 8) + j;
          if(swap_idx >= SWAPMAX) return -1;
          swap_bitmap[i] |= (1 << j);
          return swap_idx;
        }
      }
    }
  }
  return -1;
}

void free_swap_slot(int swap_idx) {
  if(swap_idx < 0 || swap_idx >= SWAPMAX) return;
  int i = swap_idx / 8;
  int j = swap_idx % 8;
  swap_bitmap[i] &= ~(1 << j);
}

struct page *lru_head = 0;

void lru_add(struct page *p) {
  if (lru_head == 0) {
    lru_head = p;
    p->next = p;
    p->prev = p;
  } else {
    struct page *tail = lru_head->prev;
    tail->next = p;
    p->prev = tail;
    p->next = lru_head;
    lru_head->prev = p;
  }
}

void lru_remove(struct page *p) {
  if (lru_head == 0 || p == 0) return;

  if (p->next == p) {
    lru_head = 0;
  } else {
    p->prev->next = p->next;
    p->next->prev = p->prev;
    if (lru_head == p) lru_head = p->next;
  }
  p->next = 0;
  p->prev = 0;
}

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;

// pa4: struct for page control
struct page pages[PHYSTOP/PGSIZE];
struct page *page_lru_head;
int num_free_pages;
int num_lru_pages;

void
kinit()
{
  initlock(&kmem.lock, "kmem");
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

// Free the page of physical memory pointed at by pa,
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

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}

extern void swapwrite(uint64 ptr, int blkno);

int swap_out(void) {
  acquire(&kmem.lock);

  if (lru_head == 0) {
    release(&kmem.lock);
    return 0;
  }

  struct page *curr = lru_head;
  struct page *victim = 0;
  int total_loops = 0;

  while (1) {
    if (++total_loops > 100000) {
      release(&kmem.lock);
      return 0;
    }

    pte_t *pte = walk(curr->pagetable, (uint64)curr->vaddr, 0);

    if (pte == 0 || (*pte & PTE_V) == 0) {
      curr = curr->next;
      if (curr == 0) curr = lru_head; 
      continue;
    }

    if (*pte & PTE_A) {
      *pte &= ~PTE_A;
      curr = curr->next;
      if (curr == 0) curr = lru_head;
    } 
    else {
      victim = curr;
      break;
    }
  }

  int swap_idx = get_free_swap_slot();
  if (swap_idx < 0) {
    release(&kmem.lock);
    return 0;
  }

  lru_remove(victim);

  pte_t *pte = walk(victim->pagetable, (uint64)victim->vaddr, 0);
  int flags = PTE_FLAGS(*pte);
  *pte = (swap_idx << 10) | flags;
  *pte &= ~PTE_V;

  if (lru_head == victim) {
    lru_head = victim->next;
  }

  release(&kmem.lock);

  uint64 pa = (victim - pages) * PGSIZE;
  
  swapwrite(pa, swap_idx);


  memset((void*)pa, 5, PGSIZE);
  struct run *r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);

  return 1;
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
// pa4: kalloc function
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;

  if (r) {
    kmem.freelist = r->next;
    release(&kmem.lock);
  } else {
    release(&kmem.lock);
    if (swap_out() == 1) {
      acquire(&kmem.lock);
      r = kmem.freelist;
      if (r) kmem.freelist = r->next;
      release(&kmem.lock);
    } else {
      printf("kalloc: out of memory\n");
      return 0;
    }
  }

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
