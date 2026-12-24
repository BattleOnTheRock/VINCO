#include "memory.h"

#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <new>

namespace {

struct Head { HANDLE heap; void* unused; };  // before every piece; 16 bytes, so what follows keeps its alignment
static_assert(sizeof(Head) == 16);

thread_local HANDLE t_heap;

}  // namespace

namespace studio {

void OwnHeap::make() { t_heap = heap_ = HeapCreate(0, 0, 0); }  // none to be had: the C runtime's does it as well
void OwnHeap::drop() {
    t_heap = nullptr;
    if (heap_) HeapDestroy(heap_);
    heap_ = nullptr;
}
void* heapHere() { return t_heap; }
void useHeap(void* heap) { t_heap = heap; }

}  // namespace studio

void* operator new(size_t bytes) {
    const HANDLE heap = t_heap;
    void* p = nullptr;
    if (bytes <= PTRDIFF_MAX) p = heap ? HeapAlloc(heap, 0, bytes + sizeof(Head)) : std::malloc(bytes + sizeof(Head));
    if (!p) throw std::bad_alloc();
    static_cast<Head*>(p)->heap = heap;
    return static_cast<Head*>(p) + 1;
}

void operator delete(void* p) noexcept {
    if (!p) return;
    Head* const head = static_cast<Head*>(p) - 1;
    if (head->heap) HeapFree(head->heap, 0, head);
    else std::free(head);
}
void operator delete(void* p, size_t) noexcept { ::operator delete(p); }
