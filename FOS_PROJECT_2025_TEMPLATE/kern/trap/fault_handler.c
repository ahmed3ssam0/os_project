/*
 * fault_handler.c
 *
 *  Created on: Oct 12, 2022
 *      Author: HP
 */

#include "trap.h"
#include <kern/proc/user_environment.h>
#include <kern/cpu/sched.h>
#include <kern/cpu/cpu.h>
#include <kern/disk/pagefile_manager.h>
#include <kern/mem/memory_manager.h>
#include <kern/mem/kheap.h>

//2014 Test Free(): Set it to bypass the PAGE FAULT on an instruction with this length and continue executing the next one
// 0 means don't bypass the PAGE FAULT
uint8 bypassInstrLength = 0;

//===============================
// REPLACEMENT STRATEGIES
//===============================
//2020
void setPageReplacmentAlgorithmLRU(int LRU_TYPE)
{
	assert(LRU_TYPE == PG_REP_LRU_TIME_APPROX || LRU_TYPE == PG_REP_LRU_LISTS_APPROX);
	_PageRepAlgoType = LRU_TYPE ;
}
void setPageReplacmentAlgorithmCLOCK(){_PageRepAlgoType = PG_REP_CLOCK;}
void setPageReplacmentAlgorithmFIFO(){_PageRepAlgoType = PG_REP_FIFO;}
void setPageReplacmentAlgorithmModifiedCLOCK(){_PageRepAlgoType = PG_REP_MODIFIEDCLOCK;}
/*2018*/ void setPageReplacmentAlgorithmDynamicLocal(){_PageRepAlgoType = PG_REP_DYNAMIC_LOCAL;}
/*2021*/ void setPageReplacmentAlgorithmNchanceCLOCK(int PageWSMaxSweeps){_PageRepAlgoType = PG_REP_NchanceCLOCK;  page_WS_max_sweeps = PageWSMaxSweeps;}
/*2024*/ void setFASTNchanceCLOCK(bool fast){ FASTNchanceCLOCK = fast; };
/*2025*/ void setPageReplacmentAlgorithmOPTIMAL(){ _PageRepAlgoType = PG_REP_OPTIMAL; };

//2020
uint32 isPageReplacmentAlgorithmLRU(int LRU_TYPE){return _PageRepAlgoType == LRU_TYPE ? 1 : 0;}
uint32 isPageReplacmentAlgorithmCLOCK(){if(_PageRepAlgoType == PG_REP_CLOCK) return 1; return 0;}
uint32 isPageReplacmentAlgorithmFIFO(){if(_PageRepAlgoType == PG_REP_FIFO) return 1; return 0;}
uint32 isPageReplacmentAlgorithmModifiedCLOCK(){if(_PageRepAlgoType == PG_REP_MODIFIEDCLOCK) return 1; return 0;}
/*2018*/ uint32 isPageReplacmentAlgorithmDynamicLocal(){if(_PageRepAlgoType == PG_REP_DYNAMIC_LOCAL) return 1; return 0;}
/*2021*/ uint32 isPageReplacmentAlgorithmNchanceCLOCK(){if(_PageRepAlgoType == PG_REP_NchanceCLOCK) return 1; return 0;}
/*2021*/ uint32 isPageReplacmentAlgorithmOPTIMAL(){if(_PageRepAlgoType == PG_REP_OPTIMAL) return 1; return 0;}

//===============================
// PAGE BUFFERING
//===============================
void enableModifiedBuffer(uint32 enableIt){_EnableModifiedBuffer = enableIt;}
uint8 isModifiedBufferEnabled(){  return _EnableModifiedBuffer ; }

void enableBuffering(uint32 enableIt){_EnableBuffering = enableIt;}
uint8 isBufferingEnabled(){  return _EnableBuffering ; }

void setModifiedBufferLength(uint32 length) { _ModifiedBufferLength = length;}
uint32 getModifiedBufferLength() { return _ModifiedBufferLength;}

//===============================
// FAULT HANDLERS
//===============================

//==================
// [0] INIT HANDLER:
//==================
void fault_handler_init()
{
	//setPageReplacmentAlgorithmLRU(PG_REP_LRU_TIME_APPROX);
	//setPageReplacmentAlgorithmOPTIMAL();
	setPageReplacmentAlgorithmCLOCK();
	//setPageReplacmentAlgorithmModifiedCLOCK();
	enableBuffering(0);
	enableModifiedBuffer(0) ;
	setModifiedBufferLength(1000);
}
//==================
// [1] MAIN HANDLER:
//==================
/*2022*/
uint32 last_eip = 0;
uint32 before_last_eip = 0;
uint32 last_fault_va = 0;
uint32 before_last_fault_va = 0;
int8 num_repeated_fault  = 0;
extern uint32 sys_calculate_free_frames() ;

struct Env* last_faulted_env = NULL;
void fault_handler(struct Trapframe *tf)
{
	/******************************************************/
	// Read processor's CR2 register to find the faulting address
	uint32 fault_va = rcr2();
	//cprintf("************Faulted VA = %x************\n", fault_va);
	//	print_trapframe(tf);
	/******************************************************/

	//If same fault va for 3 times, then panic
	//UPDATE: 3 FAULTS MUST come from the same environment (or the kernel)
	struct Env* cur_env = get_cpu_proc();
	if (last_fault_va == fault_va && last_faulted_env == cur_env)
	{
		num_repeated_fault++ ;
		if (num_repeated_fault == 3)
		{
			print_trapframe(tf);
			panic("Failed to handle fault! fault @ at va = %x from eip = %x causes va (%x) to be faulted for 3 successive times\n", before_last_fault_va, before_last_eip, fault_va);
		}
	}
	else
	{
		before_last_fault_va = last_fault_va;
		before_last_eip = last_eip;
		num_repeated_fault = 0;
	}
	last_eip = (uint32)tf->tf_eip;
	last_fault_va = fault_va ;
	last_faulted_env = cur_env;
	/******************************************************/
	//2017: Check stack overflow for Kernel
	int userTrap = 0;
	if ((tf->tf_cs & 3) == 3) {
		userTrap = 1;
	}
	if (!userTrap)
	{
		struct cpu* c = mycpu();
		//cprintf("trap from KERNEL\n");
		if (cur_env && fault_va >= (uint32)cur_env->kstack && fault_va < (uint32)cur_env->kstack + PAGE_SIZE)
			panic("User Kernel Stack: overflow exception!");
		else if (fault_va >= (uint32)c->stack && fault_va < (uint32)c->stack + PAGE_SIZE)
			panic("Sched Kernel Stack of CPU #%d: overflow exception!", c - CPUS);
#if USE_KHEAP
		if (fault_va >= KERNEL_HEAP_MAX)
			panic("Kernel: heap overflow exception!");
#endif
	}
	//2017: Check stack underflow for User
	else
	{
		//cprintf("trap from USER\n");
		if (fault_va >= USTACKTOP && fault_va < USER_TOP)
			panic("User: stack underflow exception!");
	}

	//get a pointer to the environment that caused the fault at runtime
	//cprintf("curenv = %x\n", curenv);
	struct Env* faulted_env = cur_env;
	if (faulted_env == NULL)
	{
		cprintf("\nFaulted VA = %x\n", fault_va);
		print_trapframe(tf);
		panic("faulted env == NULL!");
	}
	//check the faulted address, is it a table or not ?
	//If the directory entry of the faulted address is NOT PRESENT then
	if ( (faulted_env->env_page_directory[PDX(fault_va)] & PERM_PRESENT) != PERM_PRESENT)
	{
		faulted_env->tableFaultsCounter ++ ;
		table_fault_handler(faulted_env, fault_va);
	}
	else
	{
		if (userTrap)
		{
			/*============================================================================================*/
			//TODO: [PROJECT'25.GM#3] FAULT HANDLER I - #2 Check for invalid pointers
			//(e.g. pointing to unmarked user heap page, kernel or wrong access rights),
			//your code is here
			int perms = pt_get_page_permissions(faulted_env->env_page_directory, fault_va);
			// Case 1: Invalid user heap access
			if (fault_va >= USER_HEAP_START && fault_va < USER_HEAP_MAX)
			{
				if ((perms & PERM_UHPAGE) == 0)
				{
					cprintf("Invalid access: unmarked user heap page\n");
					env_exit();
					return;
				}
			}

			// Case 2: Kernel space access
			if (fault_va >= KERNEL_BASE)
			{
				cprintf("Invalid access: trying to access kernel space!\n");
				env_exit();
				return;
			}

			// Case 3: Read-only page
			if ((perms & PERM_PRESENT) && !(perms & PERM_WRITEABLE))
			{
				cprintf("Invalid access: tried to write to read-only page\n");
				env_exit();
				return;
			}

			/*============================================================================================*/
		}

		/*2022: Check if fault due to Access Rights */
		int perms = pt_get_page_permissions(faulted_env->env_page_directory, fault_va);
		if (perms & PERM_PRESENT)
			panic("Page @va=%x is exist! page fault due to violation of ACCESS RIGHTS\n", fault_va) ;
		/*============================================================================================*/


		// we have normal page fault =============================================================
		faulted_env->pageFaultsCounter ++ ;

//				cprintf("[%08s] user PAGE fault va %08x\n", faulted_env->prog_name, fault_va);
//				cprintf("\nPage working set BEFORE fault handler...\n");
//				env_page_ws_print(faulted_env);
		//int ffb = sys_calculate_free_frames();

		if(isBufferingEnabled())
		{
			__page_fault_handler_with_buffering(faulted_env, fault_va);
		}
		else
		{
			page_fault_handler(faulted_env, fault_va);
		}

		//		cprintf("\nPage working set AFTER fault handler...\n");
		//		env_page_ws_print(faulted_env);
		//		int ffa = sys_calculate_free_frames();
		//		cprintf("fault handling @%x: difference in free frames (after - before = %d)\n", fault_va, ffa - ffb);
	}

	/*************************************************************/
	//Refresh the TLB cache
	tlbflush();
	/*************************************************************/
}


//=========================
// [2] TABLE FAULT HANDLER:
//=========================
void table_fault_handler(struct Env * curenv, uint32 fault_va)
{
	//panic("table_fault_handler() is not implemented yet...!!");
	//Check if it's a stack page
	uint32* ptr_table;
#if USE_KHEAP
	{
		ptr_table = create_page_table(curenv->env_page_directory, (uint32)fault_va);
	}
#else
	{
		__static_cpt(curenv->env_page_directory, (uint32)fault_va, &ptr_table);
	}
#endif
}

//=========================
// [3] PAGE FAULT HANDLER:
//=========================
/* Calculate the number of page faults according th the OPTIMAL replacement strategy
 * Given:
 * 	1. Initial Working Set List (that the process started with)
 * 	2. Max Working Set Size
 * 	3. Page References List (contains the stream of referenced VAs till the process finished)
 *
 * 	IMPORTANT: This function SHOULD NOT change any of the given lists
 */
int get_optimal_num_faults(struct WS_List *initWorkingSet, int maxWSSize, struct PageRef_List *pageReferences)
{
	//TODO: [PROJECT'25.IM#1] FAULT HANDLER II - #2 get_optimal_num_faults
	//Your code is here
	//Comment the following line
	// panic("get_optimal_num_faults() is not implemented yet...!!");
	int Active_WS[maxWSSize];
	int Active_WS_size = 0;		
	
	struct WorkingSetElement *ws_elem;
    LIST_FOREACH(ws_elem, initWorkingSet) {
        Active_WS[Active_WS_size++] = ws_elem->virtual_address;
    }

    int faults = 0;

    struct PageRefElement *ref;
    LIST_FOREACH(ref, pageReferences) {
        uint32 page = ref->virtual_address;

        int hit = 0;
        for (int i = 0; i < Active_WS_size; i++) {
            if (Active_WS[i] == page) {
                hit = 1;
                break;
            }
        }

		if (hit == 1)
			continue;

		faults++;
		//placement
		if(Active_WS_size < maxWSSize){
			Active_WS[Active_WS_size++] = ref->virtual_address;
		}
		//Replacment
		else{
			int max_dist = -1;
			int index;

			// Finding the victim
			for (int i = 0; i < Active_WS_size; i++)
			{
				int dist = 0;
				struct PageRefElement *future_ref = ref->prev_next_info.le_next;
				while (future_ref != NULL)
				{
					dist++;
					if(Active_WS[i] == future_ref->virtual_address){
						break;
					}
					future_ref = future_ref->prev_next_info.le_next;
				}
				if (future_ref == NULL)
					dist = maxWSSize+10; //large number
		
				if(dist > max_dist){
					max_dist = dist;
					index = i;
				}
			}
			Active_WS[index] = ref->virtual_address;
		}
	}
	return faults;
}

// struct WS_List Active_WS_List;

void page_fault_handler(struct Env * faulted_env, uint32 fault_va)
{
#if USE_KHEAP
	if (isPageReplacmentAlgorithmOPTIMAL())
	{
		//TODO: [PROJECT'25.IM#1] FAULT HANDLER II - #1 Optimal Reference Stream
		//Your code is here
		//Comment the following line
		// panic("page_fault_handler().REPLACEMENT is not implemented yet...!!");
		if(faulted_env->replacement == 1){
			struct WorkingSetElement* ele;
			LIST_FOREACH(ele, &faulted_env->page_WS_list){
				struct WorkingSetElement* copy = kmalloc(sizeof(struct WorkingSetElement));
				copy->virtual_address = ele->virtual_address;
				// *copy = *ele;
				LIST_INSERT_TAIL(&faulted_env->Active_WS_List, copy);
			}
			faulted_env->replacement = 0;
		}
		uint32 round_faulted_va = ROUNDDOWN(fault_va, PAGE_SIZE);
		
		// the faulted element
		struct WorkingSetElement* Element = env_page_ws_list_create_element(faulted_env, round_faulted_va);
		
		// the reference element
		struct PageRefElement *ref_elem = kmalloc(sizeof(struct PageRefElement));
		ref_elem->virtual_address = round_faulted_va;
		
		uint32 *frame_ptr = NULL;
		struct FrameInfo *frame_info = get_frame_info(faulted_env->env_page_directory, round_faulted_va, &frame_ptr);

		// If faulted page not in memory, read it from disk
		if(frame_info == NULL){
			//allocat page to the faulted page
			int ret = alloc_page(faulted_env->env_page_directory, round_faulted_va, (PERM_WRITEABLE | PERM_USER ), 0);
			if(ret != 0)
				panic("page_fault_handler: can't allocate page");
	
			ret = pf_read_env_page(faulted_env, (void*)round_faulted_va);
		}
		else{
			pt_set_page_permissions(faulted_env->env_page_directory, round_faulted_va, PERM_PRESENT, 0);
		}

		// check if the faulted page in the Active WS
		bool found = 0;
		struct WorkingSetElement* elem, *tmp;
		int size = LIST_SIZE(&faulted_env->Active_WS_List);

		LIST_FOREACH_SAFE(elem, &faulted_env->Active_WS_List, tmp){
			if(ROUNDDOWN(elem->virtual_address, PAGE_SIZE) == round_faulted_va){
				found = 1;
				break;
			}
		}

		// if Active WS is FULL and not in the Active WS, reset present & delete all its pages
		if(found == 0){
			if(size == faulted_env->page_WS_max_size){
				LIST_FOREACH_SAFE(elem, &faulted_env->Active_WS_List, tmp){
					pt_set_page_permissions(faulted_env->env_page_directory, elem->virtual_address, 0, PERM_PRESENT);
					LIST_REMOVE(&faulted_env->Active_WS_List, elem);
				}
			}
		}
		if(found == 0 || frame_info == NULL){
			LIST_INSERT_TAIL(&faulted_env->Active_WS_List, Element);
			LIST_INSERT_TAIL(&faulted_env->referenceStreamList, ref_elem);
			cprintf("number of references: %d", LIST_SIZE(&faulted_env->referenceStreamList));
		}
	}
	else
	{
		struct WorkingSetElement *victimWSElement = NULL;
		uint32 wsSize = LIST_SIZE(&(faulted_env->page_WS_list));
		if(wsSize < (faulted_env->page_WS_max_size))
		{
			//TODO: [PROJECT'25.GM#3] FAULT HANDLER I - #3 placement
			//Your code is here
			//Comment the following line
			// panic("page_fault_handler().PLACEMENT is not implemented yet...!!");
			int ret = alloc_page(faulted_env->env_page_directory, fault_va, (PERM_WRITEABLE | PERM_USER ), 0);
			if(ret != 0)
				panic("page_fault_handler: can't allocate page");

			ret = pf_read_env_page(faulted_env, (void*)fault_va);
			if (ret == E_PAGE_NOT_EXIST_IN_PF)
			{
				if (!(fault_va >= USTACKBOTTOM && fault_va < USTACKTOP) && !(fault_va >= USER_HEAP_START && fault_va < USER_HEAP_MAX)) {
						env_exit();
						return;
					}
			}
			struct WorkingSetElement* Element = env_page_ws_list_create_element(faulted_env, fault_va);
			LIST_INSERT_TAIL(&(faulted_env->page_WS_list), Element);
			uint32 size = LIST_SIZE(&(faulted_env->page_WS_list));
			if (size == faulted_env->page_WS_max_size)
			{
				faulted_env->page_last_WS_element = LIST_FIRST(&faulted_env->page_WS_list);
			}
		}
		else
		{
			if (isPageReplacmentAlgorithmCLOCK())
			{
				//TODO: [PROJECT'25.IM#1] FAULT HANDLER II - #3 Clock Replacement
				//Your code is here
				//Comment the following line
				// panic("page_fault_handler().REPLACEMENT is not implemented yet...!!");
				
				struct WorkingSetElement *element;
				bool found = 0;
				uint32 round_faulted_va = ROUNDDOWN(fault_va, PAGE_SIZE);
				LIST_FOREACH(element, &faulted_env->page_WS_list){
					uint32 element_va = ROUNDDOWN(element->virtual_address, PAGE_SIZE);
					if(element_va == round_faulted_va){
						found = 1;
						break;
					}
				}
				// the element not found in the working set
				if(!found){
					
					// alloc_page(faulted_env->env_page_directory, round_faulted_va, (PERM_WRITEABLE | PERM_USER | PERM_USED), 0);
					bool replaced = 0;
					while (!replaced)
					{
						uint32 last_WS_element_va = ROUNDDOWN(faulted_env->page_last_WS_element->virtual_address, PAGE_SIZE);
						int perms = pt_get_page_permissions(faulted_env->env_page_directory, last_WS_element_va);
						
						if(faulted_env->page_last_WS_element->prev_next_info.le_next == NULL){
							faulted_env->page_last_WS_element = LIST_FIRST(&faulted_env->page_WS_list);
						}
						else{
							faulted_env->page_last_WS_element = faulted_env->page_last_WS_element->prev_next_info.le_next;
						}

						// make the used bit = 0
						if((perms & PERM_USED)){
							pt_set_page_permissions(faulted_env->env_page_directory, last_WS_element_va, 0, PERM_USED);	
						}
			
						// replace the element
						else{
							// uint32 victim_va = ROUNDDOWN(faulted_env->page_last_WS_element->virtual_address, PAGE_SIZE);
							uint32 *victim_PT_ptr = NULL;
							struct FrameInfo *victim_frame = get_frame_info(faulted_env->env_page_directory, last_WS_element_va, &victim_PT_ptr);

							if(perms & PERM_MODIFIED){
								pf_update_env_page(faulted_env, last_WS_element_va, victim_frame);
							}

							
							env_page_ws_invalidate(faulted_env, last_WS_element_va);

							allocate_frame(&victim_frame);
							int perms = (PERM_WRITEABLE | PERM_USER | PERM_USED);
							map_frame(faulted_env->env_page_directory, victim_frame, round_faulted_va, perms);
							int ret = pf_read_env_page(faulted_env, (void*)round_faulted_va);
							
							struct WorkingSetElement* Ele = env_page_ws_list_create_element(faulted_env, round_faulted_va);
							if(faulted_env->page_last_WS_element->prev_next_info.le_prev == NULL)
								LIST_INSERT_TAIL(&faulted_env->page_WS_list, Ele);
							else
								LIST_INSERT_BEFORE(&faulted_env->page_WS_list, faulted_env->page_last_WS_element, Ele);

							replaced = 1;
						}
						
					}
					
				}

			}
			else if (isPageReplacmentAlgorithmLRU(PG_REP_LRU_TIME_APPROX))
			{
				//TODO: [PROJECT'25.IM#6] FAULT HANDLER II - #2 LRU Aging Replacement
				//Your code is here
				//Comment the following line
				panic("page_fault_handler().REPLACEMENT is not implemented yet...!!");
			}
			else if (isPageReplacmentAlgorithmModifiedCLOCK())
			{
				//TODO: [PROJECT'25.IM#6] FAULT HANDLER II - #3 Modified Clock Replacement
				//Your code is here
				//Comment the following line
				panic("page_fault_handler().REPLACEMENT is not implemented yet...!!");
			}
		}
	}
#endif
}


void __page_fault_handler_with_buffering(struct Env * curenv, uint32 fault_va)
{
	panic("this function is not required...!!");
}



