# SWE3004 Operating Systems — Project 4

## Page Replacement — Swapping

Project 4 implements **page-level swapping** in xv6 to allow processes to continue running when physical memory becomes insufficient.

The project introduces swap-in, swap-out, an LRU list, and a clock-based page replacement policy.

## Project Objective

The main objectives are:

- Implement page-level swapping
- Implement swap-in and swap-out
- Manage swappable pages using an LRU list
- Implement the clock page replacement algorithm
- Track swap-space usage
- Integrate swapping with xv6's physical memory allocator

## Swapping

Swapping moves memory pages between physical memory and a backing store.

```text
Main Memory                    Swap Space
    │                              │
    │         Swap-out             │
    ├─────────────────────────────►│
    │                              │
    │          Swap-in              │
    │◄─────────────────────────────┤
    │                              │
```

### Swap-out

When physical memory is full:

```text
Free page unavailable
       ↓
Select victim page
       ↓
Write page to swap space
       ↓
Update PTE with swap location
       ↓
Clear PTE_V
       ↓
Physical page becomes reusable
```

### Swap-in

When a swapped-out page is accessed:

```text
Page fault
    ↓
Allocate physical page
    ↓
Read page from swap space
    ↓
Update PTE with physical address
    ↓
Resume execution
```

## Swappable Pages

Only user pages are eligible for swapping.

Kernel pages such as page-table pages must remain in physical memory.

Swappable pages are managed using a circular doubly linked LRU list.

```text
        ┌─────────────────────────┐
        │                         ▼
    [Page A] ⇄ [Page B] ⇄ [Page C]
        ▲                         │
        └─────────────────────────┘
```

Pages are added to or removed from the LRU list as user virtual-memory pages are mapped or unmapped.

## Clock Page Replacement

The project uses the **clock algorithm** as the page replacement policy.

The algorithm uses the RISC-V accessed bit:

```text
PTE_A = 0x40
```

A clock pointer scans the LRU list.

### Victim Selection

```text
                 ┌──────────────┐
                 │ Current Page │
                 └──────┬───────┘
                        │
                 PTE_A == 1?
                    /       \
                  Yes        No
                   │          │
             Clear PTE_A     Victim
                   │
             Move to tail
                   │
                 Next
```

If:

```text
PTE_A == 1
```

the page has been accessed recently, so the accessed bit is cleared and the page is moved toward the tail of the LRU list.

If:

```text
PTE_A == 0
```

the page is selected as the victim.

QEMU automatically sets `PTE_A` when a page is accessed.

## Swap Space Bitmap

A bitmap is used to track swap-space allocation.

```text
0 → Free
1 → Occupied
```

When a page is swapped out:

```text
swap bitmap bit = 1
```

When a page is swapped back in:

```text
swap bitmap bit = 0
```

One physical page is reserved for the swap-space bitmap.

## Page Metadata

Pages are represented using the provided page structure:

```c
struct page {
    struct page *next;
    struct page *prev;
    pagetable pagetable;
    char *vaddr;
};
```

The `next` and `prev` pointers are used to maintain the LRU list.

## Swap Functions

The skeleton code provides:

```c
void swapread(uint64 ptr, int blkno);
void swapwrite(uint64 ptr, int blkno);
void swapstat(int *nr_sectors_read,
              int *nr_sectors_write);
```

These functions provide the interface for reading from and writing to swap space and measuring swap I/O activity.

## Memory Allocation Integration

Swap-out is triggered when `kalloc()` cannot obtain a free physical page.

```text
kalloc()
   │
   ├── Free page available
   │       └── Allocate normally
   │
   └── No free page
           │
           ▼
       Find victim
           │
           ▼
       Swap-out
           │
           ▼
       Reuse physical page
```

If no swappable page exists, an out-of-memory condition is reported.

## Process Memory Management

The implementation also handles swapped pages during:

### `fork()`

Both valid pages and swapped-out pages must be handled when copying a user's virtual memory.

### Memory Deallocation

When a process releases memory:

- Valid physical pages are freed
- Corresponding LRU entries are removed
- Swapped-out pages are removed from swap-space tracking
- Corresponding PTE entries are cleared

## Testing

Because xv6 initially has a large amount of free physical memory, testing swapping requires reducing the available physical memory.

Possible ways to consume memory include:

```text
fork()
ls
sbrk()
```

Swap behavior can be monitored using:

```text
swapstat()
```

or by observing:

- LRU list length
- Number of swap-ins
- Number of swap-outs

## Key Concepts

- Virtual Memory
- Physical Memory
- Swapping
- Swap-in
- Swap-out
- Page Replacement
- Clock Algorithm
- LRU List
- Accessed Bit
- PTE
- Swap Space
- Bitmap
- Physical Page Allocation

## What I Learned

- How operating systems handle insufficient physical memory
- Page-level swapping
- Page replacement algorithms
- Clock algorithm implementation
- LRU list management
- RISC-V page-table accessed bits
- Swap-space management
- Integration between memory allocation and virtual memory

## Course

**SWE3004 Operating Systems — Sungkyunkwan University**

Spring 2026