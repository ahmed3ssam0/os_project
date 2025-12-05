/*
 * BeatyAndTheBST.c
 *
 *  Created on: Dec 5, 2025
 *      Author: user
 */

#include "BeatyAndTheBST.h"
#include <inc/dynamic_allocator.h>
//#include <stdio.h>
//#include<stdbool.h>
//#include <stdlib.h>
//#include <limits.h>
//#include <string.h>


static Node* create_node(void* data) {
    Node* node = alloc_block(sizeof(Node));
    node->data = data;
    node->left = node->right = NULL;
    return node;
}


BST* createBST(Compare compare, FreeData freeData) {
    BST* tree = alloc_block(sizeof(BST));
    if (!tree) return NULL;

    tree->root = NULL;
    tree->compare = compare;
    tree->freeData = freeData;
    return tree;
}

static void destroyNodes(Node* node, FreeData freeData) {
    if (node == NULL) return;

    destroyNodes(node->left, freeData);
    destroyNodes(node->right, freeData);

    if (freeData) {
        freeData(node->data);
    }
    free_block(node);
}

void destroyBST(BST* tree) {
    if (tree == NULL) return;

    destroyNodes(tree->root, tree->freeData);
    free_block(tree);
}


static Node* insertHelper(Node* node, void* data, Compare compare) {
    if (node == NULL) {
        return create_node(data);
    }

    int cmp = compare(data, node->data);// cmp cannot be 0
    if (cmp < 0) {
        node->left = insertHelper(node->left, data, compare);
    } else if (cmp > 0) {
        node->right = insertHelper(node->right, data, compare);
    }

    return node;
}


void insert(BST* tree, void* data) {
    if (tree == NULL) return;

    tree->root = insertHelper(tree->root, data, tree->compare);
}


static Node* findMin(Node* node) {
    while (node && node->left != NULL) {
        node = node->left;
    }
    return node;
}


static Node* removeHelper(Node* node,  void* data, Compare compare, FreeData freeData, bool* removed) {
    if (node == NULL) {
        *removed = 0;
        return NULL;
    }

    int cmp = compare(data, node->data); // here cmp can be 0
    if (cmp < 0) {
        node->left = removeHelper(node->left, data, compare, freeData, removed);
    } else if (cmp > 0) {
        node->right = removeHelper(node->right, data, compare, freeData, removed);
    } else { // Node found
        *removed = 1;

        // Node with only right child or no child
        if (node->left == NULL) {
            Node* temp = node->right;
            if (freeData) {
            	freeData(node->data);
            }
            free_block(node);
            return temp;
        }
        // Node with only left child
        if (node->right == NULL) {
            Node* temp = node->left;
            if (freeData) {
            	freeData(node->data);
            }
            free_block(node);
            return temp;
        }

        // Node with two children
        Node* temp = findMin(node->right);

        if (freeData) {
        	freeData(node->data);
        }

        node->data = temp->data;

        void* tempData = temp->data;
        temp->data = NULL;
        node->right = removeHelper(node->right, tempData, compare, NULL, removed);
        if (tempData) {
            free_block(tempData);
        }
    }

    return node;
}

bool remove(BST* tree,  void* data) {
    if (tree == NULL || tree->root == NULL) return 0;

    bool removed = 0;
    tree->root = removeHelper(tree->root, data, tree->compare, tree->freeData, &removed);
    return removed;
}


static void* searchExactHelper( Node* node, void* data, Compare compare) {
    if (node == NULL) return NULL;

    int cmp = compare(data, node->data);// cmp can be 0
    if (cmp == 0) return node->data;
    else if (cmp < 0) return searchExactHelper(node->left, data, compare);
    return searchExactHelper(node->right, data, compare);
}

void* searchExact( BST* tree, void* data) {
    if (tree == NULL) return NULL;
    return searchExactHelper(tree->root, data, tree->compare);
}

static Node* searchMaxHelper( Node * node,  void* data, Compare compare){
	while (node && node->right != NULL) {
	        node = node->right;
	}
	if(compare(node->data, data) >= 0)
		return node;
	return NULL;
}

void* searchMax( BST* tree,  void* data){
	if(tree == NULL) return NULL;
	return searchMaxHelper(tree->root, data, tree->compare);
}

void* firstAfterHelper( Node* node,  void* data, Compare compare){
	if(node == NULL) return NULL;
	int cmp = compare(node->data, data);
	if(cmp < 0)
		return NULL;
	void* tmp = firstAfterHelper(node->left, data, compare);
	if(tmp == NULL)
		return node->data;
	return tmp;
}


void* firstAfter( BST* tree,  void* data){
	if(tree == NULL) return NULL;
	return firstAfterHelper(tree->root, data, tree->compare);

}

void* firstBeforeHelper( Node* node,  void* data, Compare compare){
	if(node == NULL) return NULL;
	int cmp = compare(node->data, data);
	if(cmp > 0)
		return NULL;
	void* tmp = firstAfterHelper(node->right, data, compare);
	if(tmp == NULL)
		return node->data;
	return tmp;
}


void* firstBefore( BST* tree,  void* data){
	if(tree == NULL) return NULL;
	return firstBeforeHelper(tree->root, data, tree->compare);
}


bool isEmpty( BST* tree){
	return tree == NULL || tree->root == NULL;
}



