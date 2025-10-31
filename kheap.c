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
void kheap_init()
{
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
}

//==============================================
// [2] GET A PAGE FROM THE KERNEL FOR DA:
//==============================================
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
    if (size == 0)
        return NULL;

    if (size <= DYN_ALLOC_MAX_BLOCK_SIZE)
    {
        void *blk = alloc_block(size);
        return blk;
    }

    uint32 allocSize = ROUNDUP(size, PAGE_SIZE);
    uint32 numPages = allocSize / PAGE_SIZE;

    uint32 ptr_va = kheapPageAllocStart;

    uint32 current_start_va = 0;
    uint32 current_free_pages = 0;

    uint32 best_fit_va = 0;
    uint32 worst_fit_va = 0;
    uint32 worst_fit_size = 0;

    while (ptr_va < kheapPageAllocBreak)
    {
        if (kheap_physical_address(ptr_va) == 0)
        {
            if (current_free_pages == 0)
            {
                current_start_va = ptr_va;
            }
            current_free_pages++;
        }
        else
        {
            if (current_free_pages >= numPages)
            {
                if (current_free_pages == numPages)
                {
                    best_fit_va = current_start_va;
                    break;
                }
                else if (current_free_pages > worst_fit_size)
                {
                    worst_fit_size = current_free_pages;
                    worst_fit_va = current_start_va;
                }
            }
            current_free_pages = 0;
        }

        ptr_va += PAGE_SIZE;
    }
    if (best_fit_va == 0 && current_free_pages >= numPages)
    {
        if (current_free_pages == numPages)
        {
            best_fit_va = current_start_va;
        }
        else if (current_free_pages > worst_fit_size)
        {
            worst_fit_size = current_free_pages;
            worst_fit_va = current_start_va;
        }
    }
    uint32 found_va;
    if (best_fit_va != 0)
    {
        found_va = best_fit_va;
    }
    else if (worst_fit_va != 0)
    {
        found_va = worst_fit_va;
    }
    else
    {
        found_va = kheapPageAllocBreak;
    }

    if (found_va > KERNEL_HEAP_MAX - allocSize)
    {
        return NULL;
    }

    for (uint32 i = 0; i < numPages; i++)
    {
        get_page((void*)(found_va + i * PAGE_SIZE));
    }

    if (found_va + allocSize > kheapPageAllocBreak)
    {
        kheapPageAllocBreak = found_va + allocSize;
    }

    return (void*)found_va;
}
//=================================
// [2] FREE SPACE FROM KERNEL HEAP:
//=================================
void kfree(void* virtual_address)
{
	//TODO: [PROJECT'25.GM#2] KERNEL HEAP - #2 kfree
	//Your code is here
	//Comment the following line
	panic("kfree() is not implemented yet...!!");
}

//=================================
// [3] FIND VA OF GIVEN PA:
//=================================
unsigned int kheap_virtual_address(unsigned int physical_address)
{
	//TODO: [PROJECT'25.GM#2] KERNEL HEAP - #3 kheap_virtual_address
	//Your code is here
	//Comment the following line
	panic("kheap_virtual_address() is not implemented yet...!!");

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
    //panic("kheap_physical_address() is not implemented yet...!!");
    uint32 offset = PGOFF(virtual_address);
    int index_page_table=PTX(virtual_address);

    uint32 *page_table = NULL;
    int result = get_page_table(ptr_page_directory, virtual_address, &page_table);
    //cprintf("result:%x\n", result);
    //cprintf("page_table:%x\n", page_table);
    if (result == TABLE_IN_MEMORY)
        {
            uint32 frame_page_table=page_table[index_page_table]>>12;
            uint32 physical_address= frame_page_table*PAGE_SIZE+ offset;

            //cprintf("frame_page_table:%x\n", frame_page_table);

            //cprintf("offset:%x\n", offset);
            return physical_address;

        }
        return (uint32)0;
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
	panic("krealloc() is not implemented yet...!!");
}
