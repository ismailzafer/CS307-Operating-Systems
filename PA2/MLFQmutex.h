#include <iostream>
#include <cstdio> // for printf
#include <pthread.h>
#include <chrono>
#include <unordered_map>
#include <vector>
#include <atomic>
#include <mutex> // for mutex
#include <cmath>
#include "queue.h"
#include "park.h"

using namespace std;

class MLFQMutex {
private:

    atomic_flag guard = ATOMIC_FLAG_INIT;
    mutex printMutex; // Mutex for synchronization of printf

    int flag = 0;

    int num_levels; // Number of priority levels
    double quantum; // Quantum value for each priority level in seconds

    Garage garage; // Garage object for blocking and unblocking threads

    // Mapping of threads to their priority levels
    unordered_map<pthread_t, int> thread_levels;
    // Queues for different priority levels
    vector<Queue<pthread_t>> queues;
    // Timer variables
    unordered_map<pthread_t, chrono::high_resolution_clock::time_point> start_times;

public:
    MLFQMutex(int levels, double quantum) : num_levels(levels), quantum(quantum), queues(levels) {

    }
    void lock() {
        pthread_t self_id = pthread_self();

        while (guard.test_and_set(memory_order_acquire))
            ; //acquire guard lock by spinning
        if (flag == 0) {
            flag = 1; // lock is acquired

            // Start the timer for measuring the execution time of the critical section
            start_times[self_id] = chrono::high_resolution_clock::now();

            if (thread_levels.find(self_id) == thread_levels.end()) {
                thread_levels[self_id] = 0; 
            }
            else {

            }
            guard.clear();
        }
        else {
            garage.setPark();
            guard.clear();
            //////////////////////////////////////////////////////////////////
            pthread_t self_id = pthread_self();
            int level;
            if (thread_levels.find(self_id) == thread_levels.end()) {
                thread_levels[self_id] = 0;
                level = 0;

            }
            else {
                level = thread_levels[self_id];
               
            }
            queues[level].enqueue(self_id);
            // Synchronize access to stdout using a mutex
            printMutex.lock();
            printf("Adding thread with ID: %lu to level %d\n", self_id, level);
            fflush(stdout); // Flush stdout to ensure immediate output
            printMutex.unlock();
            ////////////////////////////////////////////////////////////////////

            garage.park();
            // Start the timer for measuring the execution time of the critical section
            start_times[self_id] = chrono::high_resolution_clock::now();

        }
    }

    void unlock() {
        pthread_t self_id = pthread_self();
        while (guard.test_and_set(memory_order_acquire))
            ; //acquire guard lock by spinning
        bool empty = true;

        pthread_t pid;
        for (auto& q : queues) {
            if (q.isEmpty()) {
                continue;
            }
            else {
                pid = q.dequeue();
                empty = false;
                break;
            }
        }

        auto end_time = chrono::high_resolution_clock::now();
        auto start_time = start_times[self_id];
        chrono::duration<double> duration = end_time - start_time;
        double execution_time = duration.count();

        if (execution_time > quantum) {
            int current_level = thread_levels[pthread_self()];
            int new_level = current_level + static_cast<int>(floor(execution_time / quantum));
            if (new_level > num_levels) {
                thread_levels[pthread_self()] = num_levels;
            }
            else {
                thread_levels[pthread_self()] = new_level;
            }
        }
        else {
            //stay same priority level
        }

        if (empty) {
            flag = 0;
        }
        else {
            garage.unpark(pid);
            //start_times[pid] = chrono::high_resolution_clock::now();
        }
        guard.clear();
        // Stop the timer and measure the execution time of the critical section

    }
    void print() {
        // Print the contents of the queues
        for (int i = 0; i < num_levels; ++i) {
            // Synchronize access to stdout using a mutex
            printMutex.lock();
            printf("Level %d: ", i);
            queues[i].print();
            printMutex.unlock();
        }
    }
};
