/*
 * BeatyAndTheBST.h
 *
 *  Created on: Dec 5, 2025
 *      Author: user
 */

#ifndef KERN_MEM_BEATYANDTHEBST_H_
#define KERN_MEM_BEATYANDTHEBST_H_

//#include <stdbool.h>
//#include <stdlib.h>

// Comparison function type: returns negative if a < b, 0 if equal, positive if a > b
typedef int (*Compare)( void*,  void*);
typedef void (*FreeData)(void*);
typedef struct Node{
	void *data;
	struct Node* left;
	struct Node* right;
} Node;

typedef struct {
	Node* root;
	Compare compare;
	FreeData freeData;
}BST;


BST* createBST(Compare compare, FreeData freeData);
void destroyBST(BST* tree);
void insert(BST* tree, void* data);
bool remove(BST* tree,  void* data);
void* searchExact( BST* tree,  void* data);
void* searchMax( BST* tree,  void* data);
//int size( BST* tree);
bool isEmpty( BST* tree);
void* firstAfter( BST* tree,  void* data);
void* firstBefore( BST* tree,  void* data);


#endif /* KERN_MEM_BEATYANDTHEBST_H_ */
