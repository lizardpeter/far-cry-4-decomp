// Waking the job system's workers one at a time.
//
// The original wakes every sleeping worker for every task. Here a scheduler wakes one, and whoever takes a task wakes
// another while tasks remain. Why no task is left behind while a worker that may run it sleeps:
//
// - A worker's state is Sleeping, Running or Incoming. It goes to sleep only by changing Running to Sleeping atomically,
//   after a search that found nothing. Incoming makes that fail, and it searches again.
// - WakeOne is called after the task is in its queue. Either it changes a worker from Sleeping, which then searches; or it
//   leaves every worker that may run the task Incoming, so each searches once more before it sleeps. A worker already
//   Incoming can be passed over: it becomes Running only by a locked exchange later than our read, and searches after that,
//   when the task is visible to every processor.
// - A woken worker may take another task than the one it was woken for. It then calls WakeOne itself for each queue that
//   still holds something, before it runs what it took. So the duty to have the task found passes on until it is taken.
// - A worker that goes back to a suspended task instead of searching wakes all the others, as the original does.
#pragma once

struct WakeState {
    enum : long { Sleeping, Running, Incoming };
};

// `Worker` has MayRun(mask), GetState(), ExchangeState(state) and Signal(). True if a sleeping one was woken.
template <class Worker> bool WakeOne(Worker* const* workers, unsigned int count, unsigned long mask) {
    // From the last: the first two are the game loop's and the renderer's.
    for (unsigned int i = count; i-- != 0;) {
        Worker* worker = workers[i];
        if (!worker || !worker->MayRun(mask) || worker->GetState() == WakeState::Incoming)
            continue;
        if (worker->ExchangeState(WakeState::Incoming) == WakeState::Sleeping) {
            worker->Signal();
            return true;
        }
    }
    return false;
}
