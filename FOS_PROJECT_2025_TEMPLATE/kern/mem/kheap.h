#ifndef FOS_KERN_KHEAP_H_
#define FOS_KERN_KHEAP_H_

#ifndef FOS_KERNEL
# error "This is a FOS kernel header; user programs should not #include it"
#endif

#include <inc/types.h>
#include <inc/memlayout.h>

/*2017*/
//Values for user heap placement strategy
#define KHP_PLACE_CONTALLOC 0x0
#define KHP_PLACE_FIRSTFIT 	0x1
#define KHP_PLACE_BESTFIT 	0x2
#define KHP_PLACE_NEXTFIT 	0x3
#define KHP_PLACE_WORSTFIT 	0x4
#define KHP_PLACE_CUSTOMFIT 0x5

//=================================
// HASH TABLES
//=================================
#define TABLE_SIZE 1024
#define DELETED_NODE ((kheap *)-1)
#define REV_TABLE_SIZE NUM_OF_KHEAP_PAGES
#define REV_DELETED_NODE ((kheap *)-1)

typedef struct
{
	uint32 vaORpa;
	uint32 numPagesORva;
} kheap;

void init_hash_table();
unsigned int hash(uint32 va_pa,int size);
void table_insert(uint32 pa_va, uint32 va_numPages, int size);
kheap *table_lookup(uint32 va_pa, int size);
void entry_delete(uint32 va_pa, int size);


kheap *reverse_table[REV_TABLE_SIZE];
kheap *hash_table[TABLE_SIZE];
//=================================


//TODO: [PROJECT'25.GM#2] KERNEL HEAP - #0 Page Alloc Limits [GIVEN]
uint32 kheapPageAllocStart ;
uint32 kheapPageAllocBreak ;
uint32 kheapPlacementStrategy;

/*2025*/ //Replaced by setter & getter function
static inline void set_kheap_strategy(uint32 strategy){kheapPlacementStrategy = strategy;}
static inline uint32 get_kheap_strategy(){return kheapPlacementStrategy ;}

//***********************************
void kheap_init();

void* kmalloc(unsigned int size);
void kfree(void* virtual_address);
void *krealloc(void *virtual_address, unsigned int new_size);

unsigned int kheap_virtual_address(unsigned int physical_address);
unsigned int kheap_physical_address(unsigned int virtual_address);

int numOfKheapVACalls ;


#endif // FOS_KERN_KHEAP_H_
