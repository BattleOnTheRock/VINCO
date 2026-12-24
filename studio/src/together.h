// The module's threads: how they are started, and work shared between this thread and helpers.
#pragma once
#include <functional>
#include <memory>

namespace studio {

// Starts body(with) on a thread of its own and gives its handle. Its stack is there from the first moment: one that is only reserved needs a new page in the middle
// of the work, and when there is none, not even catch (...) has room to run and the process ends. Null: no memory for a thread, which can be told.
void* startThread(unsigned(__stdcall* body)(void*), void* with);

// The module works behind everything else, so that the game keeps its processors. On a full computer such a thread gets one every few seconds only,
// so nobody may depend on it as long as it is there. Any thread may say these of any other.
void behind(void* thread);
void inTurn(void* thread);     // no longer behind: one of many. For work that has been waited for long enough
void waitedFor(void* thread);  // before all usual threads: for the moment until it lets go of what somebody else needs

// How many helpers this computer lends to one picture.
int helpersHere();

// Up to `most` threads that help with round after round of work, whatever it is for. They are started when a round needs them, work behind everything else and sleep in between.
// Nobody waits for a helper that has not found a processor yet, or has not even begun: the work is done without it.
// Only their end is waited for, so keep them as long as there may be more to do. All starts and ends go through one lock of the process, and on a full computer somebody
// may hold it for a second: a thread of the game without a processor is enough. Who waited for that with every picture would show almost none.
class Helpers {
public:
    explicit Helpers(int most);
    ~Helpers();  // sends them home
    Helpers(const Helpers&) = delete;
    Helpers& operator=(const Helpers&) = delete;
    int most() const { return most_; }

    // One round: runs work(0) to work(count - 1), each once, on this thread and the helpers. `who` is 0 for this thread, then 1, 2, ... up to most().
    // Comes back when nothing of it runs any more. When one piece of work throws, the rest is left out and it is thrown here. Fewer helpers than asked for are no fault.
    void share(int count, const std::function<void(int index, int who)>& work);

    void sendHome();  // waits until all of them have ended. The next round starts others

private:
    struct Crew;
    const int most_;
    std::unique_ptr<Crew> crew_;  // null: no memory for it, and this thread works alone
};

}  // namespace studio
