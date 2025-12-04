/*
 * dynamic_allocator.c
 *
 *  Created on: Sep 21, 2023
 *      Author: HP
 */
#include <inc/assert.h>
#include <inc/string.h>
#include "../inc/dynamic_allocator.h"

//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//==================================
//==================================
// [1] GET PAGE VA:
//==================================
__inline__ uint32 to_page_va(struct PageInfoElement *ptrPageInfo)
{
	if (ptrPageInfo < &pageBlockInfoArr[0] || ptrPageInfo >= &pageBlockInfoArr[DYN_ALLOC_MAX_SIZE/PAGE_SIZE])
			panic("to_page_va called with invalid pageInfoPtr");
	//Get start VA of the page from the corresponding Page Info pointer
	int idxInPageInfoArr = (ptrPageInfo - pageBlockInfoArr);
	return dynAllocStart + (idxInPageInfoArr << PGSHIFT);
}

//==================================
// [2] GET PAGE INFO OF PAGE VA:
//==================================
__inline__ struct PageInfoElement * to_page_info(uint32 va)
{
	int idxInPageInfoArr = (va - dynAllocStart) >> PGSHIFT;
	if (idxInPageInfoArr < 0 || idxInPageInfoArr >= DYN_ALLOC_MAX_SIZE/PAGE_SIZE)
		panic("to_page_info called with invalid pa");
	return &pageBlockInfoArr[idxInPageInfoArr];
}

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//

//==================================
// [1] INITIALIZE DYNAMIC ALLOCATOR:
//==================================
bool is_initialized = 0;
void initialize_dynamic_allocator(uint32 daStart, uint32 daEnd)
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		assert(daEnd <= daStart + DYN_ALLOC_MAX_SIZE);
		is_initialized = 1;
	}
	//==================================================================================
	//==================================================================================
	//TODO: [PROJECT'25.GM#1] DYNAMIC ALLOCATOR - #1 initialize_dynamic_allocator
	//Your code is here
	dynAllocStart = daStart;
	dynAllocEnd = daEnd;
	LIST_INIT(&freePagesList);
	for (int i = 0; i < LOG2_MAX_SIZE - LOG2_MIN_SIZE + 1; ++i) {
		LIST_INIT(&freeBlockLists[i]);
	}

	for (uint32 i = dynAllocStart; i < dynAllocEnd; i += PAGE_SIZE) {
		struct PageInfoElement* page = to_page_info(i);
		page->block_size = 0;
		page->num_of_free_blocks = 0;
	    LIST_INSERT_TAIL(&freePagesList, page);
	}

	//Comment the following line
	//panic("initialize_dynamic_allocator() Not implemented yet");

}

//===========================
// [2] GET BLOCK SIZE:
//===========================
__inline__ uint32 get_block_size(void *va)
{
	//TODO: [PROJECT'25.GM#1] DYNAMIC ALLOCATOR - #2 get_block_size
	//Your code is here

	uint32 conv_va = (uint32)va - dynAllocStart;
	uint32 page_num = conv_va >> PGSHIFT;
	uint32 blk_size = pageBlockInfoArr[page_num].block_size;
	return blk_size;

	//Comment the following line
	//panic("get_block_size() Not implemented yet");
}

//===========================
// 3) ALLOCATE BLOCK:
//===========================
void *alloc_block(uint32 size)
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		assert(size <= DYN_ALLOC_MAX_BLOCK_SIZE);
	}
	//==================================================================================
	//==================================================================================
	//TODO: [PROJECT'25.GM#1] DYNAMIC ALLOCATOR - #3 alloc_block
	//Your code is here
	if (size == 0) {
		return NULL;
	}


	uint32 nearest_pow2_num = size;
	nearest_pow2_num--;
	nearest_pow2_num |= nearest_pow2_num >> 1;
	nearest_pow2_num |= nearest_pow2_num >> 2;
	nearest_pow2_num |= nearest_pow2_num >> 4;
	nearest_pow2_num |= nearest_pow2_num >> 8;
	nearest_pow2_num |= nearest_pow2_num >> 16;
	nearest_pow2_num++;

	if (nearest_pow2_num < DYN_ALLOC_MIN_BLOCK_SIZE) nearest_pow2_num = DYN_ALLOC_MIN_BLOCK_SIZE;
	uint32 power = 32 - 1 - __builtin_clz(nearest_pow2_num); //__builtin_clz: counting leading zeros

	int free_block_idx = power - LOG2_MIN_SIZE;
	struct BlockElement *blk = LIST_FIRST(&freeBlockLists[free_block_idx]);

	if (blk != NULL) {
		LIST_REMOVE(&freeBlockLists[free_block_idx], blk);
		struct PageInfoElement* blk_page = to_page_info((uint32)blk);
		blk_page->num_of_free_blocks--;

		return (void*)blk;
	}

	//no free block (allocating a new page)
	struct PageInfoElement* new_page = LIST_FIRST(&freePagesList);
	if (new_page == NULL) {
		for (int i = free_block_idx + 1; i < LOG2_MAX_SIZE - LOG2_MIN_SIZE + 1; i++) {
			blk = LIST_FIRST(&freeBlockLists[i]);
			if (blk != NULL) {
				LIST_REMOVE(&freeBlockLists[i], blk);
				struct PageInfoElement* blk_page = to_page_info((uint32)blk);
				blk_page->num_of_free_blocks--;

				return (void*)blk;
			}
		}
		panic("There is no more free space.");
	}

	uint32 page_va = to_page_va(new_page);
	int ret_page = get_page((void*)page_va);
	if (ret_page != 0) {
		return NULL;
	}

	LIST_REMOVE(&freePagesList, new_page);
	new_page->block_size = nearest_pow2_num;
	new_page->num_of_free_blocks = PAGE_SIZE / nearest_pow2_num;

	for (int i = 0; i < new_page->num_of_free_blocks; ++i) {
		struct BlockElement* new_blk = (struct BlockElement*)(page_va + i * nearest_pow2_num); //pointer for each block in the page
		LIST_INSERT_TAIL(&freeBlockLists[free_block_idx], new_blk);
	}

	blk = LIST_FIRST(&freeBlockLists[free_block_idx]);
	LIST_REMOVE(&freeBlockLists[free_block_idx], blk);
	new_page->num_of_free_blocks--;

	return (void*)blk;

	//Comment the following line
	//panic("alloc_block() Not implemented yet");

	//TODO: [PROJECT'25.BONUS#1] DYNAMIC ALLOCATOR - block if no free block
}


//===========================
// [4] FREE BLOCK:
//===========================
void free_block(void *va)
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		assert((uint32)va >= dynAllocStart && (uint32)va < dynAllocEnd);
	}
	//==================================================================================
	//==================================================================================

	//TODO: [PROJECT'25.GM#1] DYNAMIC ALLOCATOR - #4 free_block
	//Your code is here
	uint32 blk_sz = get_block_size(va);
	uint32 power = 32 - 1 - __builtin_clz(blk_sz); //__builtin_clz: counting leading zeros
	int free_block_idx = power - LOG2_MIN_SIZE;

	struct PageInfoElement* blk_page = to_page_info((uint32)va);
	struct BlockElement* blk = (struct BlockElement*)va;
	LIST_INSERT_TAIL(&freeBlockLists[free_block_idx], blk);
	blk_page->num_of_free_blocks++;

	if (blk_page->num_of_free_blocks == PAGE_SIZE / blk_sz) {
		struct BlockElement* del_blk;
		LIST_FOREACH(del_blk, &freeBlockLists[free_block_idx]) {
			LIST_REMOVE(&freeBlockLists[free_block_idx], del_blk);
		}

		blk_page->block_size = 0;
		blk_page->num_of_free_blocks = 0;

		return_page((void*)to_page_va(blk_page));
		LIST_INSERT_TAIL(&freePagesList, blk_page);
	}
	//Comment the following line
//	panic("free_block() Not implemented yet");
}

//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//

//===========================
// [1] REALLOCATE BLOCK:
//===========================
void *realloc_block(void* va, uint32 new_size)
{
	//TODO: [PROJECT'25.BONUS#2] KERNEL REALLOC - realloc_block
	//Your code is here
	//Comment the following line
	//panic("realloc_block() Not implemented yet");
	if (va == NULL) {
		if (new_size == 0) return NULL;
		return alloc_block(new_size);
	}

	if (new_size == 0) {
		free_block(va);
		return NULL;
	}

	assert((uint32)va >= dynAllocStart && (uint32)va < dynAllocEnd);

	uint32 old_sz = get_block_size(va);

	if (old_sz == 0) {
		return NULL;
	}

	uint32 nearest_pow2_num = new_size;
	nearest_pow2_num--;
	nearest_pow2_num |= nearest_pow2_num >> 1;
	nearest_pow2_num |= nearest_pow2_num >> 2;
	nearest_pow2_num |= nearest_pow2_num >> 4;
	nearest_pow2_num |= nearest_pow2_num >> 8;
	nearest_pow2_num |= nearest_pow2_num >> 16;
	nearest_pow2_num++;

	if (nearest_pow2_num < DYN_ALLOC_MIN_BLOCK_SIZE) nearest_pow2_num = DYN_ALLOC_MIN_BLOCK_SIZE;

	if (nearest_pow2_num == old_sz) {
		return va;
	}

	void *new_va = alloc_block(new_size);
	if (new_va == NULL) {
		return NULL;
	}

	uint32 copy = (old_sz < new_size) ? old_sz : new_size;
	memcpy(new_va, va, copy);

	free_block(va);

	return new_va;
}

