// A heap of the module's own for everything that belongs to a model. The heap of the process is the game's: hundreds of vectors made and freed there leave holes,
// and after sixty models it kept 15 to 30 MB for itself although nothing was in use any more. This one goes back to the system as a whole.
// Threads that use none (the menu's, the tests') take their memory from the C runtime as usual. A piece knows where it came from, so any thread may free it.
#pragma once

namespace studio {

// While it lives, `new` of the thread that made it, and of the helpers while they work for that thread (together.h), takes memory from it. Everything has to be freed before it goes.
class OwnHeap {
public:
    OwnHeap() { make(); }
    ~OwnHeap() { drop(); }
    OwnHeap(const OwnHeap&) = delete;
    OwnHeap& operator=(const OwnHeap&) = delete;
    void renew() { drop(), make(); }

private:
    void make();
    void drop();
    void* heap_ = nullptr;
};

void* heapHere();  // null: the C runtime's
void useHeap(void* heap);

}  // namespace studio
