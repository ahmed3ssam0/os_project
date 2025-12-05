#include "kheap.h"
#include "BeatyAndTheBST.c"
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


int compare( void* a,  void *b){
	 FreePages* pa = ( FreePages*)a;
	 FreePages* pb = ( FreePages*)b;

	if(pa->numPages == pb->numPages){
		if(pa->va == 0 || pb->va == 0)
			return 0;
		if(pa->va < pb->va)
			return -1;
		else if(pa->va > pb->va)
			return 1;
		return 0;
	}
	if(pa->numPages < pb->numPages)
		return -1;
	return 1;
}


void freepagebst(){
	// this function do nothing till now
}


struct kspinlock kheap_lock;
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
	init_array();
//	LIST_INIT(&freepage);
	freePagesBST = createBST(compare, freepagebst);

}

//==============================================
// [2] GET A PAGE FROM THE KERNEL FOR DA:
//==============================================
void init_array() {
    for (uint32 i = 0; i < NUM_OF_KHEAP_PAGES; i++)
        NumPages[i] = 0;
}

uint32 hash(uint32 va) {
    return (va - KERNEL_HEAP_START) >> 12;
}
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

	if (size == 0)
	{
		return NULL;
	}

	if (size <= DYN_ALLOC_MAX_BLOCK_SIZE)
	{
		void *blk = alloc_block(size);
		return blk;
	}

	acquire_kspinlock(&kheap_lock);
	uint32 allocSize = ROUNDUP(size, PAGE_SIZE);
	uint32 numPages = allocSize / PAGE_SIZE;

	FreePages* best_fit = NULL;
	FreePages* worst_fit = NULL;

	// Create a temporary FreePages structure for searching
	FreePages searchKey;
	searchKey.numPages = numPages;
	searchKey.va = 0;

	// Search for exact fit
	best_fit = (FreePages*)searchExact(freePagesBST, &searchKey);

	// Search for worst fit (largest block)
	FreePages maxSearchKey;
	maxSearchKey.numPages = 0;  // Search for any block with pages >= needed
	maxSearchKey.va = 0;
	worst_fit = (FreePages*)searchMax(freePagesBST, &maxSearchKey);

	// Check if worst_fit is actually large enough
	if (worst_fit && worst_fit->numPages < numPages) {
		worst_fit = NULL;
	}

	uint32 found_va = 0;

	// Priority: exact fit first, then worst fit, then break allocator
	if (best_fit) {
		found_va = best_fit->va;
		// Remove the exact fit from BST
		remove(freePagesBST, best_fit);
		free_block(best_fit);
	}
	else if (worst_fit) {
		found_va = worst_fit->va;
		// Remove old entry
		remove(freePagesBST, worst_fit);

		// If there's leftover space, create new entry
		if (worst_fit->numPages > numPages) {
			FreePages* leftover = alloc_block(sizeof(FreePages));
			if (leftover) {
				leftover->va = worst_fit->va + numPages * PAGE_SIZE;
				leftover->numPages = worst_fit->numPages - numPages;
				insert(freePagesBST, leftover);
			}
		}
		free_block(worst_fit);
	}
	else {
		// No fit found, allocate from break
		found_va = kheapPageAllocBreak;
	}

	// Check if allocation would exceed heap limit
	if (found_va > KERNEL_HEAP_MAX - allocSize || found_va == 0)
	{
		release_kspinlock(&kheap_lock);
		return NULL;
	}

	// Map the pages
	for (uint32 i = 0; i < numPages; i++)
	{
		// Ensure we're not trying to map NULL page
		if (!get_page((void *)(found_va + i * PAGE_SIZE))) {
			// Cleanup partially mapped pages
			for (uint32 j = 0; j < i; j++) {
				// Unmap already mapped pages
				// This depends on your page table implementation
			}
			release_kspinlock(&kheap_lock);
			return NULL;
		}
	}

	// Update break if needed
	if (found_va + allocSize > kheapPageAllocBreak)
		kheapPageAllocBreak = found_va + allocSize;

	// Store number of pages for kfree
	NumPages[hash(found_va)] = numPages;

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

	uint32 va = (uint32)virtual_address;

	if (va >= KERNEL_HEAP_START && va < dynAllocEnd)
	{
		free_block(virtual_address);
		return;
	}
	else if (va >= kheapPageAllocStart && va < KERNEL_HEAP_MAX)
	{
		acquire_kspinlock(&kheap_lock);
		uint32 numPages = NumPages[hash(va)];
		if (numPages == 0)
		{
			cprintf("kfree: address not found\n");
			release_kspinlock(&kheap_lock);
			return;
		}

		for (uint32 i = 0; i < numPages; i++)
			return_page((void *)(va + i * PAGE_SIZE));


		if (va + numPages * PAGE_SIZE == kheapPageAllocBreak)
		{
			while (kheapPageAllocBreak > kheapPageAllocStart &&
				   kheap_physical_address(kheapPageAllocBreak - PAGE_SIZE) == 0)
			{
				kheapPageAllocBreak -= PAGE_SIZE;
			}
		}
		else {

		    uint32 end_va   = va + numPages * PAGE_SIZE;
		    FreePages *vp = alloc_block(sizeof(FreePages));
		    vp->va = va;
		    vp->numPages = numPages;
		    FreePages *prev = firstBefore(freePagesBST, vp);
		    FreePages *next = NULL;



//		    LIST_FOREACH(vp, &freepage) {
//		        if (vp->va + vp->numPages * PAGE_SIZE == va)
//		            prev = vp;
//
//		        if (vp->va == end_va)
//		            next = vp;
//		    }

		    if (prev && next) {
		        prev->numPages += numPages + next->numPages;
//		        LIST_REMOVE(&freepage, next);
		        remove(freePagesBST, next);
		        free_block(next);
		    }
		    else if (prev) {
		        prev->numPages += numPages;
		    }
		    else if (next) {
		        next->va = va;
		        next->numPages += numPages;
		    }
		    else {
		        FreePages *new_freepage = alloc_block(sizeof(FreePages));
		        new_freepage->va = va;
		        new_freepage->numPages = numPages;
//		        LIST_INSERT_TAIL(&freepage, new_freepage);
		        insert(freePagesBST, new_freepage);
		    }
		}
		NumPages[hash(va)] = 0;
	}
	else
	{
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

    return physical_to_virtual(ptr_page_directory,physical_address);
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

	return virtual_to_physical(ptr_page_directory,virtual_address);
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
        if (new_size == old_size)
            return virtual_address;
        void *new_block = NULL;
        if (new_size <= DYN_ALLOC_MAX_BLOCK_SIZE)
            new_block = alloc_block(new_size);
        else
            new_block = kmalloc(new_size);
        if (new_block == NULL)
            return NULL;
        memcpy(new_block, virtual_address, old_size);
        free_block(virtual_address);
        return new_block;
    }

    acquire_kspinlock(&kheap_lock);
    uint32 old_pages = NumPages[hash(old_va)];
    if (old_pages == 0) {
        release_kspinlock(&kheap_lock);
        return NULL;
    }

    uint32 old_bytes = old_pages * PAGE_SIZE;
    uint32 new_pages = ROUNDUP(new_size, PAGE_SIZE) / PAGE_SIZE;

    if (new_pages <= old_pages) {
        if (new_pages < old_pages) {
            uint32 first_free_va = old_va + new_pages * PAGE_SIZE;
            for (uint32 i = 0; i < (old_pages - new_pages); ++i)
                return_page((void*)(first_free_va + i * PAGE_SIZE));
        	NumPages[hash(old_va)] = new_pages;
            if (old_va + old_pages * PAGE_SIZE == kheapPageAllocBreak) {
                while (kheapPageAllocBreak > kheapPageAllocStart &&
                       kheap_physical_address(kheapPageAllocBreak - PAGE_SIZE) == 0)
                    kheapPageAllocBreak -= PAGE_SIZE;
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
        for (uint32 i = 0; i < needed; ++i)
            get_page((void*)(next_va + i * PAGE_SIZE));
    	NumPages[hash(old_va)] = new_pages;
        if (old_va + new_pages * PAGE_SIZE > kheapPageAllocBreak)
            kheapPageAllocBreak = old_va + new_pages * PAGE_SIZE;
        release_kspinlock(&kheap_lock);
        return virtual_address;
    }

    release_kspinlock(&kheap_lock);
    void *new_va = kmalloc(new_size);
    if (new_va == NULL)
        return NULL;

    uint32 copy_bytes = old_bytes;
    if (new_size < copy_bytes)
        copy_bytes = new_size;

    memcpy(new_va, virtual_address, copy_bytes);
    kfree(virtual_address);
    return new_va;
}



