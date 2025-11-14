#include "kheap.h"

#include <inc/memlayout.h>
#include <inc/dynamic_allocator.h>
#include <kern/conc/sleeplock.h>
#include <kern/proc/user_environment.h>
#include <kern/mem/memory_manager.h>
#include "../conc/kspinlock.h"

//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//

//==============================================
// [1] INITIALIZE KERNEL HEAP:
//==============================================
//TODO: [PROJECT'25.GM#2] KERNEL HEAP - #0 kheap_init [GIVEN]
//Remember to initialize locks (if any)

struct kspinlock kheap_lock;
void init_hash_table();
void init_reverse_table();
void kheap_init()
{
	init_kspinlock(&kheap_lock, "kheap_lock");
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		initialize_dynamic_allocator(KERNEL_HEAP_START, KERNEL_HEAP_START + DYN_ALLOC_MAX_SIZE);
		set_kheap_strategy(KHP_PLACE_CUSTOMFIT);
		kheapPageAllocStart = dynAllocEnd + PAGE_SIZE;
		kheapPageAllocBreak = kheapPageAllocStart;
	}
	//==================================================================================
	//==================================================================================
	init_hash_table();
	init_reverse_table();
}

//==============================================
// [2] GET A PAGE FROM THE KERNEL FOR DA:
//==============================================

//================================================
#define TABLE_SIZE 1024
#define DELETED_NODE ((kheap_va *)-1)
#define REV_TABLE_SIZE 2048
#define REV_DELETED_NODE ((rev_entry *)-1)

typedef struct
{
	uint32 va;
	uint32 numPages;
} kheap_va;

typedef struct
{
	uint32 pa;
	uint32 va;
} rev_entry;

static rev_entry *reverse_table[REV_TABLE_SIZE];
static kheap_va *hash_table[TABLE_SIZE];

unsigned int hash(uint32 va)
{
	return (va >> 12) % TABLE_SIZE;
}

// Initialize the hash table
void init_hash_table()
{
	for (int i = 0; i < TABLE_SIZE; i++)
		hash_table[i] = NULL;
}

bool hash_table_insert(kheap_va *p)
{
	if (p == NULL)
		return 0;

	unsigned int index = hash(p->va);

	for (int i = 0; i < TABLE_SIZE; i++)
	{
		unsigned int try_index = (index + i) % TABLE_SIZE;
		if (hash_table[try_index] == NULL || hash_table[try_index] == DELETED_NODE)
		{
			hash_table[try_index] = p;
			return 1;
		}
	}
	return 0;
}

kheap_va *hash_table_lookup(uint32 va)
{
	unsigned int index = hash(va);

	for (int i = 0; i < TABLE_SIZE; i++)
	{
		unsigned int try_index = (index + i) % TABLE_SIZE;

		if (hash_table[try_index] == NULL)
			return NULL;

		if (hash_table[try_index] == DELETED_NODE)
			continue;

		if (hash_table[try_index]->va == va)
			return hash_table[try_index];
	}
	return NULL;
}

kheap_va *hash_table_delete(uint32 va)
{
	unsigned int index = hash(va);

	for (int i = 0; i < TABLE_SIZE; i++)
	{
		unsigned int try_index = (index + i) % TABLE_SIZE;

		if (hash_table[try_index] == NULL)
			return NULL;

		if (hash_table[try_index] == DELETED_NODE)
			continue;

		if (hash_table[try_index]->va == va)
		{
			kheap_va *tmp = hash_table[try_index];
			hash_table[try_index] = DELETED_NODE;
			return tmp;
		}
	}
	return NULL;
}
//************************************************
//$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
//************************************************
void init_reverse_table()
{
	for (int i = 0; i < REV_TABLE_SIZE; i++)
		reverse_table[i] = NULL;
}

unsigned int rev_hash(uint32 pa)
{
	return (pa >> 12) % REV_TABLE_SIZE;
}

bool rev_table_insert(uint32 pa, uint32 va)
{
	unsigned int index = rev_hash(pa);
	for (int i = 0; i < REV_TABLE_SIZE; i++)
	{
		unsigned int try_index = (index + i) % REV_TABLE_SIZE;
		if (reverse_table[try_index] == NULL || reverse_table[try_index] == REV_DELETED_NODE)
		{
			rev_entry *entry = (rev_entry *)alloc_block(sizeof(rev_entry));
			if (entry == NULL)
				return 0;
			entry->pa = ROUNDDOWN(pa, PAGE_SIZE);
			entry->va = va;
			reverse_table[try_index] = entry;
			return 1;
		}
	}
	return 0;
}

bool rev_table_delete(uint32 pa)
{
	unsigned int index = rev_hash(pa);
	for (int i = 0; i < REV_TABLE_SIZE; i++)
	{
		unsigned int try_index = (index + i) % REV_TABLE_SIZE;
		if (reverse_table[try_index] == NULL)
			return 0;
		if (reverse_table[try_index] == REV_DELETED_NODE)
			continue;
		if (reverse_table[try_index]->pa == pa)
		{
			free_block(reverse_table[try_index]);
			reverse_table[try_index] = REV_DELETED_NODE;
			return 1;
		}
	}
	return 0;
}

rev_entry *rev_table_lookup(uint32 pa)
{
	unsigned int index = rev_hash(pa);
	for (int i = 0; i < REV_TABLE_SIZE; i++)
	{
		unsigned int try_index = (index + i) % REV_TABLE_SIZE;
		if (reverse_table[try_index] == NULL)
			return NULL;
		if (reverse_table[try_index] == REV_DELETED_NODE)
			continue;
		if (reverse_table[try_index]->pa == pa)
			return reverse_table[try_index];
	}
	return NULL;
}
//************************************************
//================================================
int get_page(void* va)
{
	int ret = alloc_page(ptr_page_directory, ROUNDDOWN((uint32)va, PAGE_SIZE), PERM_WRITEABLE, 1);
	if (ret < 0)
		panic("get_page() in kern: failed to allocate page from the kernel");
	return 0;
}

//==============================================
// [3] RETURN A PAGE FROM THE DA TO KERNEL:
//==============================================
void return_page(void* va)
{
	uint32 pa = kheap_physical_address((uint32)va);
	if (pa != 0)
	{
		uint32 pa_page = ROUNDDOWN(pa, PAGE_SIZE);
		rev_table_delete(pa_page);
	}

	unmap_frame(ptr_page_directory, ROUNDDOWN((uint32)va, PAGE_SIZE));
}

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
//===================================
// [1] ALLOCATE SPACE IN KERNEL HEAP:
//===================================
void* kmalloc(unsigned int size)
{
	//TODO: [PROJECT'25.GM#2] KERNEL HEAP - #1 kmalloc
	//Your code is here
	//Comment the following line
	acquire_kspinlock(&kheap_lock);

	if (size == 0)
	{
		release_kspinlock(&kheap_lock);
		return NULL;
	}

	if (size <= DYN_ALLOC_MAX_BLOCK_SIZE)
	{
		void *blk = alloc_block(size);
		release_kspinlock(&kheap_lock);
		return blk;
	}

	uint32 allocSize = ROUNDUP(size, PAGE_SIZE);
	uint32 numPages = allocSize / PAGE_SIZE;

	uint32 ptr_va = kheapPageAllocStart;
	uint32 start_va = 0, free_pages = 0;
	uint32 best_fit_va = 0, worst_fit_va = 0, worst_fit_size = 0;

	while (ptr_va < kheapPageAllocBreak)
	{
		if (kheap_physical_address(ptr_va) == 0)
		{
			if (free_pages == 0)
				start_va = ptr_va;
			free_pages++;
		}
		else
		{
			if (free_pages >= numPages)
			{
				if (free_pages == numPages)
				{
					best_fit_va = start_va;
					break;
				}
				else if (free_pages > worst_fit_size)
				{
					worst_fit_size = free_pages;
					worst_fit_va = start_va;
				}
			}
			free_pages = 0;
		}
		ptr_va += PAGE_SIZE;
	}

	if (best_fit_va == 0 && free_pages >= numPages)
	{
		if (free_pages == numPages)
			best_fit_va = start_va;
		else if (free_pages > worst_fit_size)
		{
			worst_fit_size = free_pages;
			worst_fit_va = start_va;
		}
	}

	uint32 found_va = best_fit_va ? best_fit_va : (worst_fit_va ? worst_fit_va : kheapPageAllocBreak);

	if (found_va > KERNEL_HEAP_MAX - allocSize)
	{
		release_kspinlock(&kheap_lock);
		return NULL;
	}

	for (uint32 i = 0; i < numPages; i++)
	{
		get_page((void *)(found_va + i * PAGE_SIZE));
		uint32 pa = kheap_physical_address((found_va + i * PAGE_SIZE));
		rev_table_insert(pa, (found_va + i * PAGE_SIZE));
	}

	if (found_va + allocSize > kheapPageAllocBreak)
		kheapPageAllocBreak = found_va + allocSize;

	kheap_va *entry = (kheap_va *)alloc_block(sizeof(kheap_va));
	entry->va = found_va;
	entry->numPages = numPages;
	hash_table_insert(entry);

	release_kspinlock(&kheap_lock);
	return (void *)found_va;
	//TODO: [PROJECT'25.BONUS#3] FAST PAGE ALLOCATOR
}

//=================================
// [2] FREE SPACE FROM KERNEL HEAP:
//=================================
void kfree(void* virtual_address)
{
	//TODO: [PROJECT'25.GM#2] KERNEL HEAP - #2 kfree
	//Your code is here
	//Comment the following line
	if (virtual_address == NULL)
		return;

	acquire_kspinlock(&kheap_lock);
	uint32 va = (uint32)virtual_address;

	if (va >= KERNEL_HEAP_START && va < dynAllocEnd)
	{
		free_block(virtual_address);
		release_kspinlock(&kheap_lock);
		return;
	}
	else if (va >= kheapPageAllocStart && va < KERNEL_HEAP_MAX)
	{
		kheap_va *entry = hash_table_lookup(va);
		if (entry == NULL)
		{
			cprintf("kfree: address not found\n");
			release_kspinlock(&kheap_lock);
			return;
		}

		for (uint32 i = 0; i < entry->numPages; i++)
			return_page((void *)(va + i * PAGE_SIZE));

		if (va + entry->numPages * PAGE_SIZE == kheapPageAllocBreak)
		{
			while (kheapPageAllocBreak > kheapPageAllocStart &&
				   kheap_physical_address(kheapPageAllocBreak - PAGE_SIZE) == 0)
			{
				kheapPageAllocBreak -= PAGE_SIZE;
			}
		}
		kheap_va *deleted = hash_table_delete(va);
		if (deleted)
			free_block(deleted);
	}
	else
	{
		release_kspinlock(&kheap_lock);
		panic("kfree: invalid virtual address!");
		return;
	}

	release_kspinlock(&kheap_lock);
}

//=================================
// [3] FIND VA OF GIVEN PA:
//=================================
unsigned int kheap_virtual_address(unsigned int physical_address)
{
	//TODO: [PROJECT'25.GM#2] KERNEL HEAP - #3 kheap_virtual_address
	//Your code is here
	//Comment the following line
	if (physical_address == 0)
			return 0;
	unsigned int offset = PGOFF(physical_address);
	uint32 pa_page = ROUNDDOWN(physical_address, PAGE_SIZE);
	rev_entry *tmp = rev_table_lookup(pa_page);
	if (tmp == NULL)
		return 0;
	return tmp->va + offset;
	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
}

//=================================
// [4] FIND PA OF GIVEN VA:
//=================================
unsigned int kheap_physical_address(unsigned int virtual_address)
{
	//TODO: [PROJECT'25.GM#2] KERNEL HEAP - #4 kheap_physical_address
	//Your code is here
	//Comment the following line
	uint32 offset = PGOFF(virtual_address);
	int index_page_table = PTX(virtual_address);

	uint32 *page_table = NULL;
	int result = get_page_table(ptr_page_directory, virtual_address, &page_table);

	if (result == TABLE_IN_MEMORY)
	{
		uint32 frame_page_table = page_table[index_page_table] >> 12;
		uint32 physical_address = frame_page_table * PAGE_SIZE + offset;
		return physical_address;
	}
	return 0;
	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
}

//=================================================================================//
//============================== BONUS FUNCTION ===================================//
//=================================================================================//
// krealloc():

//	Attempts to resize the allocated space at "virtual_address" to "new_size" bytes,
//	possibly moving it in the heap.
//	If successful, returns the new virtual_address, in which case the old virtual_address must no longer be accessed.
//	On failure, returns a null pointer, and the old virtual_address remains valid.

//	A call with virtual_address = null is equivalent to kmalloc().
//	A call with new_size = zero is equivalent to kfree().

extern __inline__ uint32 get_block_size(void *va);

void *krealloc(void *virtual_address, uint32 new_size)
{
	//TODO: [PROJECT'25.BONUS#2] KERNEL REALLOC - krealloc
	//Your code is here
	//Comment the following line
    if (virtual_address == NULL)
        return kmalloc(new_size);
    if (new_size == 0) {
        kfree(virtual_address);
        return NULL;
    }
    uint32 old_va = (uint32)virtual_address;
    if (old_va >= KERNEL_HEAP_START && old_va < dynAllocEnd) {
        uint32 old_size = get_block_size(virtual_address);
        if (new_size <= old_size) {
            return virtual_address;
        }
        void *new_block = NULL;
        if (new_size <= DYN_ALLOC_MAX_BLOCK_SIZE) {
            new_block = alloc_block(new_size);
        } else {
            new_block = kmalloc(new_size);
        }

        if (new_block == NULL) {
            return NULL;
        }

        memcpy(new_block, virtual_address, old_size);
        free_block(virtual_address);

        return new_block;
    }
    acquire_kspinlock(&kheap_lock);
    kheap_va *info = hash_table_lookup(old_va);
    if (info == NULL) {
        release_kspinlock(&kheap_lock);
        return info;
    }

    uint32 old_pages = info->numPages;
    uint32 old_bytes = old_pages * PAGE_SIZE;
    uint32 new_pages = ROUNDUP(new_size, PAGE_SIZE) / PAGE_SIZE;
    if (new_pages <= old_pages) {
        if (new_pages < old_pages) {
            uint32 first_free_va = old_va + new_pages * PAGE_SIZE;
            for (uint32 i = 0; i < (old_pages - new_pages); ++i) {
                return_page((void*)(first_free_va + i * PAGE_SIZE));
            }
            info->numPages = new_pages;

            if (old_va + old_pages * PAGE_SIZE == kheapPageAllocBreak) {
                while (kheapPageAllocBreak > kheapPageAllocStart &&
                       kheap_physical_address(kheapPageAllocBreak - PAGE_SIZE) == 0) {
                    kheapPageAllocBreak -= PAGE_SIZE;
                }
            }
        }
        release_kspinlock(&kheap_lock);
        return virtual_address;
    }
    uint32 needed = new_pages - old_pages;
    uint32 next_va = old_va + old_pages * PAGE_SIZE;
    bool can_expand = 1;
    for (uint32 i = 0; i < needed; ++i) {
        if (kheap_physical_address(next_va + i * PAGE_SIZE) != 0) {
            can_expand = 0;
            break;
        }
    }

    if (can_expand) {
        for (uint32 i = 0; i < needed; ++i) {
            get_page((void*)(next_va + i * PAGE_SIZE));
        }
        info->numPages = new_pages;
        if (old_va + new_pages * PAGE_SIZE > kheapPageAllocBreak)
            kheapPageAllocBreak = old_va + new_pages * PAGE_SIZE;

        release_kspinlock(&kheap_lock);
        return virtual_address;
    }
    release_kspinlock(&kheap_lock);
    void *new_va = kmalloc(new_size);
    if (new_va == NULL) {
        return NULL;
    }
    uint32 copy_bytes = old_bytes;
    if (new_size < copy_bytes) copy_bytes = new_size;
    memcpy(new_va, virtual_address, copy_bytes);
    kfree(virtual_address);
    return new_va;
}
