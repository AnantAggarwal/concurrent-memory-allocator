#pragma once
#include <mutex>
#include <cstddef>
#include <iostream>
#include <windows.h>

class ConcurrentAllocator{
private:
	struct blockHeader{
		int free;
		size_t size;
		BlockHeader* next;
	}

	struct blockHeader* global_base = nullptr;
	const size_t META_SIZE = sizeof(struct blockHeader);
	void* memory_pool;

	struct blockHeader* get_memory_pool(size_t arena_size){
		void* arena_ptr = VirtualAlloc(nullptr, arena_size + META_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
		return arena_ptr;
	}

	struct blockHeader* find_free_block(size_t size){
		struct blockHeader* current_block = global_base;
		while(current_block && (current_block->size >= size && current_block->free==1)){
			current = current->next;
		}

		return current;
	}

public:
	ConcurrentAllocator(size_t total_bytes){
		memory_pool = get_memory_pool(total_bytes + META_SIZE);
	}

}