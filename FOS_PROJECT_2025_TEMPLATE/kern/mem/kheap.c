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

#define TABLE_SIZE 1024
#define DELETED_NODE ((kheap *)-1)
#define REV_TABLE_SIZE 2048
#define REV_DELETED_NODE ((kheap *)-1)
void init_hash_table();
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
	init_hash_table(TABLE_SIZE);
	init_hash_table(REV_TABLE_SIZE);
}

//==============================================
// [2] GET A PAGE FROM THE KERNEL FOR DA:
//==============================================

//==============================================
// HASH TABLES
//==============================================

typedef struct
{
	uint32 vaORpa;
	uint32 numPagesORva;
} kheap;

static kheap *reverse_table[REV_TABLE_SIZE];
static kheap *hash_table[TABLE_SIZE];

unsigned int hash(uint32 va_pa,int size)
{
	return (va_pa >> 12) % size;
}

void init_hash_table(int size)
{
	for (int i = 0; i < size; i++){
		if (size == 1024) {
		    hash_table[i] = NULL;
		} else {
		    reverse_table[i] = NULL;
		}
	}
}

static void table_insert(uint32 pa_va, uint32 va_numPages, int size)
{
	kheap **table;
	kheap *deleted_marker;

	if (size == TABLE_SIZE) {
		table = hash_table;
		deleted_marker = DELETED_NODE;
	} else if (size == REV_TABLE_SIZE) {
		table = reverse_table;
		deleted_marker = REV_DELETED_NODE;
	}
	unsigned int index = hash(pa_va, size);
	for (int i = 0; i < size; i++)
	{
		unsigned int try_index = (index + i) % size;
		if (table[try_index] == NULL || table[try_index] == deleted_marker)
		{
			kheap *entry = (kheap *)alloc_block(sizeof(kheap));
			if (entry == NULL)
				return;

			if (size == REV_TABLE_SIZE) {
				entry->vaORpa = ROUNDDOWN(pa_va, PAGE_SIZE);
			} else {
				entry->vaORpa = pa_va;
			}

			entry->numPagesORva = va_numPages;
			table[try_index] = entry;
			return;
		}
	}
}

static kheap *table_lookup(uint32 va_pa, int size)
{
	kheap **table;
	kheap *deleted_marker;

	if (size == TABLE_SIZE) {
		table = hash_table;
		deleted_marker = DELETED_NODE;
	} else if (size == REV_TABLE_SIZE) {
		table = reverse_table;
		deleted_marker = REV_DELETED_NODE;
	}

	unsigned int index = hash(va_pa, size);
	for (int i = 0; i < size; i++)
	{
		unsigned int try_index = (index + i) % size;
		if (table[try_index] == NULL)
			return NULL;
		if (table[try_index] == deleted_marker)
			continue;
		if (table[try_index]->vaORpa == va_pa)
			return table[try_index];
	}
	return NULL;
}

static void entry_delete(uint32 va_pa, int size)
{
	kheap **table;
	kheap *deleted_marker;

	if (size == TABLE_SIZE) {
		table = hash_table;
		deleted_marker = DELETED_NODE;
	} else if (size == REV_TABLE_SIZE) {
		table = reverse_table;
		deleted_marker = REV_DELETED_NODE;
	}
	unsigned int index = hash(va_pa, size);
	for (int i = 0; i < size; i++)
	{
		unsigned int try_index = (index + i) % size;
		if (table[try_index] == NULL)
			return;
		if (table[try_index] == deleted_marker)
			continue;
		if (table[try_index]->vaORpa == va_pa)
		{
			free_block(table[try_index]);
			table[try_index] = deleted_marker;
			return;
		}
	}
}
//************************************************
//$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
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
		entry_delete(pa_page,REV_TABLE_SIZE);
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
		table_insert(pa, (found_va + i * PAGE_SIZE),REV_TABLE_SIZE);
	}

	if (found_va + allocSize > kheapPageAllocBreak)
		kheapPageAllocBreak = found_va + allocSize;

	table_insert(found_va,numPages,TABLE_SIZE);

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
		kheap *entry = table_lookup(va,TABLE_SIZE);
		if (entry == NULL)
		{
			cprintf("kfree: address not found\n");
			release_kspinlock(&kheap_lock);
			return;
		}

		for (uint32 i = 0; i < entry->numPagesORva; i++)
			return_page((void *)(va + i * PAGE_SIZE));

		if (va + entry->numPagesORva * PAGE_SIZE == kheapPageAllocBreak)
		{
			while (kheapPageAllocBreak > kheapPageAllocStart &&
				   kheap_physical_address(kheapPageAllocBreak - PAGE_SIZE) == 0)
			{
				kheapPageAllocBreak -= PAGE_SIZE;
			}
		}
		entry_delete(va,TABLE_SIZE);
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
	kheap *tmp = table_lookup(pa_page,REV_TABLE_SIZE);
	if (tmp == NULL)
		return 0;
	return tmp->numPagesORva + offset;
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
    kheap *info = table_lookup(old_va,TABLE_SIZE);
    if (info == NULL) {
        release_kspinlock(&kheap_lock);
        return NULL;
    }

    uint32 old_pages = info->numPagesORva;
    uint32 old_bytes = old_pages * PAGE_SIZE;
    uint32 new_pages = ROUNDUP(new_size, PAGE_SIZE) / PAGE_SIZE;
    if (new_pages <= old_pages) {
        if (new_pages < old_pages) {
            uint32 first_free_va = old_va + new_pages * PAGE_SIZE;
            for (uint32 i = 0; i < (old_pages - new_pages); ++i) {
                return_page((void*)(first_free_va + i * PAGE_SIZE));
            }
            info->numPagesORva = new_pages;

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
        info->numPagesORva = new_pages;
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
