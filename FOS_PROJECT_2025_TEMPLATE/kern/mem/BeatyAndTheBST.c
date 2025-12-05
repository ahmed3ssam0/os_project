/*
 * BeatyAndTheBST.c
 *
 *  Created on: Dec 5, 2025
 *      Author: user
 */


#include "BeatyAndTheBST.h"
#include <stdio.h>
#include<stdbool.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>


static Node* create_node(void* data) {
    Node* node = malloc(sizeof(Node));
    node->data = data;
    node->left = node->right = NULL;
    return node;
}


BST* createBST(Compare compare, FreeData freeData) {
    BST* tree = malloc(sizeof(BST));
    if (!tree) return NULL;

    tree->root = NULL;
    tree->compare = compare;
    tree->freeData = freeData;
    return tree;
}

static void destroyNodes(Node* node, FreeData freeData) {
    if (node == NULL) return;

    destroy_nodes(node->left, freeData);
    destroy_nodes(node->right, freeData);

    if (freeData) {
        freedata(node->data);
    }
    free(node);
}

void destroyBST(BST* tree) {
    if (tree == NULL) return;

    destroyNodes(tree->root, tree->freeData);
    free(tree);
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


static Node* removeHelper(Node* node, const void* data, Compare compare, FreeData freeData, bool* removed) {
    if (node == NULL) {
        *removed = false;
        return NULL;
    }

    int cmp = compare(data, node->data); // here cmp can be 0
    if (cmp < 0) {
        node->left = removeHelper(node->left, data, compare, freeData, removed);
    } else if (cmp > 0) {
        node->right = removeHelper(node->right, data, compare, freeData, removed);
    } else { // Node found
        *removed = true;

        // Node with only right child or no child
        if (node->left == NULL) {
            Node* temp = node->right;
            if (freeData) {
                free_data(node->data);
            }
            free(node);
            return temp;
        }
        // Node with only left child
        if (node->right == NULL) {
            Node* temp = node->left;
            if (free_data) {
                free_data(node->data);
            }
            free(node);
            return temp;
        }

        // Node with two children
        Node* temp = findMin(node->right);

        if (free_data) {
            free_data(node->data);
        }

        node->data = temp->data;

        void* tempData = temp->data;
        temp->data = NULL;
        node->right = remove_helper(node->right, tempData, compare, NULL, removed);
        if (tempData) {
            free(tempData);
        }
    }

    return node;
}

bool remove(BST* tree, const void* data) {
    if (tree == NULL || tree->root == NULL) return false;

    bool removed = false;
    tree->root = remove_helper(tree->root, data, tree->compare, tree->freeData, &removed);
    return removed;
}


static void* searchExactHelper(const Node* node, const void* data, Compare compare) {
    if (node == NULL) return NULL;

    int cmp = compare(data, node->data);// cmp can be 0
    if (cmp == 0) return data;
    else if (cmp < 0) return searchExactHelper(node->left, data, compare);
    return searchExactHelper(node->right, data, compare);
}

void* searchExact(const BST* tree, const void* data) {
    if (tree == NULL) return NULL;
    return searchExactHelper(tree->root, data, tree->compare);
}

static Node* searchMaxHelper(const Node * node, const void* data, Compare compare){
	while (node && node->right != NULL) {
	        node = node->right;
	}
	if(compare(node->data, data) >= 0)
		return node;
	return NULL;
}

void* searchMax(const BST* tree, const void* data){
	if(tree == NULL) return NULL;
	return searchMaxHelper(tree->root, data, tree->compare);
}

void* firstAfterHelper(const Node* node, const void* data, Compare compare){
	if(node == NULL) return NULL;
	int cmp = compare(node->data, data);
	if(cmp < 0)
		return NULL;
	void* tmp = firstAfterHelper(node->left, data, compare);
	if(tmp == NULL)
		return data;
	return tmp;
}


void* firstAfter(const BST* tree, const void* data){
	if(tree == NULL) return NULL;
	return firstAfterHelper(tree->root, data, tree->compare);

}

void* firstBeforeHelper(const Node* node, const void* data, Compare compare){
	if(node == NULL) return NULL;
	int cmp = compare(node->data, data);
	if(cmp > 0)
		return NULL;
	void* tmp = firstAfterHelper(node->right, data, compare);
	if(tmp == NULL)
		return data;
	return tmp;
}


void* firstBefore(const BST* tree, const void* data){
	if(tree == NULL) return NULL;
	return firstBeforeHelper(tree->root, data, tree->compare);
}


bool isEmpty(const BST* tree){
	return tree == NULL || tree->root == NULL;
}



