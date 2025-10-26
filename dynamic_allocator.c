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
	for (int i = 8; i < PAGE_SIZE/2; i *= 2) {
		LIST_INIT(&freeBlockLists[i]);
	}

	for (int i = 0; i < DYN_ALLOC_MAX_SIZE/PAGE_SIZE; ++i) {
		struct PageInfoElement page;
		page.block_size = 0;
		page.num_of_free_blocks = 0;
		pageBlockInfoArr[i] = page;
		get_page(&pageBlockInfoArr[i]);
	    LIST_INSERT_TAIL(&freePagesList, &pageBlockInfoArr[i]);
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

	uint32 conv_va = (uint32)va;
	uint32 page_num = conv_va >> 12;
	uint16 blk_size = pageBlockInfoArr[page_num].block_size;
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
	if (size == 0) return NULL;

	uint32 nearest_pow2_num = size;
	nearest_pow2_num--;
	nearest_pow2_num |= nearest_pow2_num >> 1;
	nearest_pow2_num |= nearest_pow2_num >> 2;
	nearest_pow2_num |= nearest_pow2_num >> 4;
	nearest_pow2_num |= nearest_pow2_num >> 8;
	nearest_pow2_num |= nearest_pow2_num >> 16;
	nearest_pow2_num++;


	if (nearest_pow2_num < DYN_ALLOC_MIN_BLOCK_SIZE) nearest_pow2_num = DYN_ALLOC_MIN_BLOCK_SIZE;


	if (LIST_LAST(&freeBlockLists[nearest_pow2_num]) != NULL) {
		struct BlockElement *blk = LIST_LAST(&freeBlockLists[nearest_pow2_num]);
		LIST_REMOVE(&freeBlockLists[nearest_pow2_num], blk);
		for (int i = 0; i < DYN_ALLOC_MAX_SIZE/PAGE_SIZE; ++i) {
			if (pageBlockInfoArr[i].block_size == nearest_pow2_num)
				pageBlockInfoArr[i].num_of_free_blocks--;
			if (pageBlockInfoArr[i].num_of_free_blocks == PAGE_SIZE / nearest_pow2_num) {
				pageBlockInfoArr[i].num_of_free_blocks = 0;
				pageBlockInfoArr[i].block_size = 0;
				LIST_INSERT_TAIL(&freePagesList, &pageBlockInfoArr[i]);
			}
		}
		return (void *)blk;
	}

	//No Free Block (Taking a new Page)
	struct PageInfoElement* new_page = LIST_LAST(&freePagesList);
	if (new_page == NULL) return NULL;
	LIST_REMOVE(&freePagesList, new_page);
	new_page->block_size = nearest_pow2_num;
	new_page->num_of_free_blocks = PAGE_SIZE / nearest_pow2_num;

	uint32 page_start = to_page_va(new_page);
	for (int i = 0; i < new_page->num_of_free_blocks; i++) {
		struct BlockElement* blk = (struct BlockElement*)(page_start + i * nearest_pow2_num); //pointer for each block in the page
		LIST_INSERT_TAIL(&freeBlockLists[nearest_pow2_num], blk);
	}
	struct BlockElement* alloc_blk = LIST_LAST(&freeBlockLists[nearest_pow2_num]);
	LIST_REMOVE(&freeBlockLists[nearest_pow2_num], alloc_blk);

	return (void *)alloc_blk;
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
	//Comment the following line
	panic("free_block() Not implemented yet");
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
	panic("realloc_block() Not implemented yet");
}
