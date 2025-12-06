#include <inc/lib.h>

//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//

//==============================================
// [1] INITIALIZE USER HEAP:
//==============================================
//struct uspinlock uheap_lock;
int __firstTimeFlag = 1;
void uheap_init() {
	if (__firstTimeFlag) {
		initialize_dynamic_allocator(USER_HEAP_START,
				USER_HEAP_START + DYN_ALLOC_MAX_SIZE);
		uheapPlaceStrategy = sys_get_uheap_strategy();
		uheapPageAllocStart = dynAllocEnd + PAGE_SIZE;
		uheapPageAllocBreak = uheapPageAllocStart;
		__firstTimeFlag = 0;
//		init_uspinlock(&uheap_lock, "uheap_lock", 1);
	}
}

//==============================================
// [2] GET A PAGE FROM THE KERNEL FOR DA:
//==============================================
int get_page(void* va) {
	int ret = __sys_allocate_page(ROUNDDOWN(va, PAGE_SIZE),
			PERM_USER | PERM_WRITEABLE | PERM_UHPAGE);
	if (ret < 0)
		panic("get_page() in user: failed to allocate page from the kernel");
	return 0;
}

//==============================================
// [3] RETURN A PAGE FROM THE DA TO KERNEL:
//==============================================
void return_page(void* va) {
	int ret = __sys_unmap_frame(ROUNDDOWN((uint32 )va, PAGE_SIZE));
	if (ret < 0)
		panic("return_page() in user: failed to return a page to the kernel");
}

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
struct info {
	uint32 numpages;
	bool allocated;
};
struct info UserNumPages[NUM_OF_UHEAP_PAGES];

uint32 hash(uint32 va) {
	return (va - USER_HEAP_START) >> 12;
}

uint32 custom_fit(uint32 numPages){
	uint32 ptr_va = uheapPageAllocStart;
		uint32 start_va = 0, free_pages = 0;
		uint32 best_fit_va = 0, worst_fit_va = 0, worst_fit_size = 0;

		while (ptr_va < uheapPageAllocBreak) {
			if (UserNumPages[hash(ptr_va)].allocated == 0) {
				if (free_pages == 0)
					start_va = ptr_va;
				free_pages++;
			} else {
				if (free_pages >= numPages) {
					if (free_pages == numPages) {
						best_fit_va = start_va;
						break;
					} else if (free_pages > worst_fit_size) {
						worst_fit_size = free_pages;
						worst_fit_va = start_va;
					}
				}
				free_pages = 0;
			}
			ptr_va += PAGE_SIZE;
		}

		if (best_fit_va == 0 && free_pages >= numPages) {
			if (free_pages == numPages)
				best_fit_va = start_va;
			else if (free_pages > worst_fit_size) {
				worst_fit_size = free_pages;
				worst_fit_va = start_va;
			}
		}

		uint32 found_va =
				best_fit_va ?
						best_fit_va :
						(worst_fit_va ? worst_fit_va : uheapPageAllocBreak);
return found_va;
}
//=================================
// [1] ALLOCATE SPACE IN USER HEAP:
//=================================
void* malloc(uint32 size) {
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0)
		return NULL;
	//==============================================================
	//TODO: [PROJECT'25.IM#2] USER HEAP - #1 malloc
	//Your code is here
	//Comment the following line
//	panic("malloc() is not implemented yet...!!");
	if (size <= DYN_ALLOC_MAX_BLOCK_SIZE) {
		void *blk = alloc_block(size);
		return blk;
	}

	//acquire_uspinlock(&uheap_lock);
	uint32 allocSize = ROUNDUP(size, PAGE_SIZE);
	uint32 numPages = allocSize / PAGE_SIZE;

	uint32 found_va = custom_fit(numPages);
	if (found_va > USER_HEAP_MAX - allocSize) {
		//release_uspinlock(&uheap_lock);
		return NULL;
	}

	if (found_va > uheapPageAllocBreak - allocSize)
		uheapPageAllocBreak = found_va + allocSize;

	for (uint32 i = 0; i < numPages; i++) {
		UserNumPages[hash(found_va + i * PAGE_SIZE)].allocated = 1;
	}
	UserNumPages[hash(found_va)].numpages = numPages;

	sys_allocate_user_mem(found_va, allocSize);
	//release_uspinlock(&uheap_lock);
	return (void *) found_va;
}

//=================================
// [2] FREE SPACE FROM USER HEAP:
//=================================
void free(void* virtual_address) {
	//TODO: [PROJECT'25.IM#2] USER HEAP - #3 free
	//Your code is here
	//Comment the following line
//	panic("free() is not implemented yet...!!");
	if (virtual_address == NULL)
		return;

	uint32 va = (uint32) virtual_address;

	if (va >= dynAllocStart && va < dynAllocEnd) {
		free_block(virtual_address);
		return;
	} else if (va >= uheapPageAllocStart && va < USER_HEAP_MAX) {
		//acquire_uspinlock(&uheap_lock);
		uint32 numPages = UserNumPages[hash(va)].numpages;
		if (numPages == 0) {
			cprintf("kfree: address not found\n");
			//release_uspinlock(&uheap_lock);
			return;
		}

		sys_free_user_mem(va, numPages * PAGE_SIZE);
		for (uint32 i = 0; i < numPages; i++) {
			UserNumPages[hash(va + i * PAGE_SIZE)].allocated = 0;
		}
		UserNumPages[hash(va)].numpages = 0;
		if (va + numPages * PAGE_SIZE == uheapPageAllocBreak) {
			while (uheapPageAllocBreak > uheapPageAllocStart
					&& UserNumPages[hash(uheapPageAllocBreak - PAGE_SIZE)].allocated
							== 0) {
				uheapPageAllocBreak -= PAGE_SIZE;
			}
		}
	} else {
		panic("kfree: invalid virtual address!");
		return;
	}

	//release_uspinlock(&uheap_lock);

}

//=================================
// [3] ALLOCATE SHARED VARIABLE:
//=================================
void* smalloc(char *sharedVarName, uint32 size, uint8 isWritable) {
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	////acquire_uspinlock(&uheap_lock);
	if (size == 0) {
		return NULL;
	}

	//acquire_uspinlock(&uheap_lock);
	uint32 allocSize = ROUNDUP(size, PAGE_SIZE);
	uint32 numPages = allocSize / PAGE_SIZE;

	uint32 found_va_share = custom_fit(numPages);

	if (found_va_share > USER_HEAP_MAX - allocSize) {
		//release_uspinlock(&uheap_lock);
		return NULL;
	}

	if (found_va_share > uheapPageAllocBreak - allocSize)
		uheapPageAllocBreak = found_va_share + allocSize;

	for (uint32 i = 0; i < numPages; i++) {
		UserNumPages[hash(found_va_share + i * PAGE_SIZE)].allocated = 1;
	}
	UserNumPages[hash(found_va_share)].numpages = numPages;

	int object_kh = sys_create_shared_object(sharedVarName, allocSize, isWritable, (void *) found_va_share);
	//release_uspinlock(&uheap_lock);
	if (object_kh < 0)
		return NULL;

	return (void *) found_va_share;
	//TODO: [PROJECT'25.IM#3] SHARED MEMORY - #2 smalloc
	//Your code is here
	//Comment the following line
	//panic("smalloc() is not implemented yet...!!");
}

//========================================
// [4] SHARE ON ALLOCATED SHARED VARIABLE:
//========================================
void* sget(int32 ownerEnvID, char *sharedVarName) {
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	//==============================================================
	uint32 size = sys_size_of_shared_object(ownerEnvID, sharedVarName);

	if (size == 0)
		return NULL;

	//acquire_uspinlock(&uheap_lock);
	uint32 allocSize = ROUNDUP(size, PAGE_SIZE);
	uint32 numPages = allocSize / PAGE_SIZE;

	uint32 found_va_share = custom_fit(numPages);

	if (found_va_share > USER_HEAP_MAX - allocSize) {
		//release_uspinlock(&uheap_lock);
		return NULL;
	}

	if (found_va_share > uheapPageAllocBreak - allocSize)
		uheapPageAllocBreak = found_va_share + allocSize;

	for (uint32 i = 0; i < numPages; i++) {
		UserNumPages[hash(found_va_share + i * PAGE_SIZE)].allocated = 1;
	}
	UserNumPages[hash(found_va_share)].numpages = numPages;

	int share_object_kh = sys_get_shared_object(ownerEnvID, sharedVarName,(void *) found_va_share);
	//release_uspinlock(&uheap_lock);
	if (share_object_kh < 0)
		return NULL;
	return (void *) found_va_share;
	//TODO: [PROJECT'25.IM#3] SHARED MEMORY - #4 sget
	//Your code is here
	//Comment the following line
	//panic("sget() is not implemented yet...!!");
}

//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//

//=================================
// REALLOC USER SPACE:
//=================================
//	Attempts to resize the allocated space at "virtual_address" to "new_size" bytes,
//	possibly moving it in the heap.
//	If successful, returns the new virtual_address, in which case the old virtual_address must no longer be accessed.
//	On failure, returns a null pointer, and the old virtual_address remains valid.

//	A call with virtual_address = null is equivalent to malloc().
//	A call with new_size = zero is equivalent to free().

//  Hint: you may need to use the sys_move_user_mem(...)
//		which switches to the kernel mode, calls move_user_mem(...)
//		in "kern/mem/chunk_operations.c", then switch back to the user mode here
//	the move_user_mem() function is empty, make sure to implement it.
void *realloc(void *virtual_address, uint32 new_size) {
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	//==============================================================
	panic("realloc() is not implemented yet...!!");
}

//=================================
// FREE SHARED VARIABLE:
//=================================
//	This function frees the shared variable at the given virtual_address
//	To do this, we need to switch to the kernel, free the pages AND "EMPTY" PAGE TABLES
//	from main memory then switch back to the user again.
//
//	use sys_delete_shared_object(...); which switches to the kernel mode,
//	calls delete_shared_object(...) in "shared_memory_manager.c", then switch back to the user mode here
//	the delete_shared_object() function is empty, make sure to implement it.
void sfree(void* virtual_address) {
	//TODO: [PROJECT'25.BONUS#5] EXIT #2 - sfree
	//Your code is here
	//Comment the following line
	panic("sfree() is not implemented yet...!!");

	//	1) you should find the ID of the shared variable at the given address
	//	2) you need to call sys_freeSharedObject()
}

//==================================================================================//
//========================== MODIFICATION FUNCTIONS ================================//
//==================================================================================//
