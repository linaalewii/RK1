#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

using namespace std;

namespace {

    const int NUM_ORDERS = 12;
    const int PROCESSING_WORKERS = 3;
    const int DELIVERY_WORKERS = 2;

    class CountingSemaphore {
    public:
        explicit CountingSemaphore(int initial_count) : count_(initial_count) {}

        void acquire() {
            unique_lock<mutex> lk(mtx_);
            cv_.wait(lk, [this] { return count_ > 0; });
            --count_;
        }

        void release() {
            lock_guard<mutex> lk(mtx_);
            ++count_;
            cv_.notify_one();
        }

    private:
        mutex mtx_;
        condition_variable cv_;
        int count_;
    };

    mutex mtx_pending;
    queue<int> pending_orders;

    mutex mtx_ready;
    queue<int> ready_for_delivery;

    CountingSemaphore sem_pending{ NUM_ORDERS };
    CountingSemaphore sem_ready_for_delivery{ 0 };

    atomic<int> orders_completed{ 0 };
    atomic<int> orders_delivered{ 0 };

    void process_order(int id) {
        this_thread::sleep_for(chrono::milliseconds(30 + (id % 5) * 15));
    }

    void deliver_order(int id) {
        this_thread::sleep_for(chrono::milliseconds(25 + (id % 4) * 10));
    }

    void processing_worker(int worker_id) {
        for (;;) {
            sem_pending.acquire();

            int order_id = -1;
            {
                lock_guard<mutex> lk(mtx_pending);
                if (pending_orders.empty()) {
                    return;
                }
                order_id = pending_orders.front();
                pending_orders.pop();
            }

            cout << "[processing] worker " << worker_id << " order " << order_id << "\n";
            process_order(order_id);

            {
                lock_guard<mutex> lk(mtx_ready);
                ready_for_delivery.push(order_id);
            }
            sem_ready_for_delivery.release();

            int n = orders_completed.fetch_add(1) + 1;
            if (n == NUM_ORDERS) {
                for (int i = 0; i < PROCESSING_WORKERS; ++i) {
                    sem_pending.release();
                }
            }
        }
    }

    void delivery_worker(int worker_id) {
        for (;;) {
            sem_ready_for_delivery.acquire();

            int order_id = -1;
            {
                lock_guard<mutex> lk(mtx_ready);
                if (ready_for_delivery.empty()) {
                    return;
                }
                order_id = ready_for_delivery.front();
                ready_for_delivery.pop();
            }

            cout << "[delivery] worker " << worker_id << " order " << order_id << "\n";
            deliver_order(order_id);

            int n = orders_delivered.fetch_add(1) + 1;
            if (n == NUM_ORDERS) {
                for (int i = 0; i < DELIVERY_WORKERS; ++i) {
                    sem_ready_for_delivery.release();
                }
            }
        }
    }

}/*

int main() {
    cout << "=== Orders: processing (" << PROCESSING_WORKERS
        << ") -> delivery (" << DELIVERY_WORKERS << ") ===\n\n";

    for (int i = 0; i < NUM_ORDERS; ++i) {
        pending_orders.push(i);
    }

    auto t0 = chrono::high_resolution_clock::now();

    vector<thread> proc_threads;
    for (int w = 0; w < PROCESSING_WORKERS; ++w) {
        proc_threads.emplace_back(processing_worker, w);
    }

    vector<thread> del_threads;
    for (int w = 0; w < DELIVERY_WORKERS; ++w) {
        del_threads.emplace_back(delivery_worker, w);
    }

    for (auto& th : proc_threads) {
        th.join();
    }

    for (auto& th : del_threads) {
        th.join();
    }

    auto t1 = chrono::high_resolution_clock::now();
    auto ms = chrono::duration_cast<chrono::milliseconds>(t1 - t0).count();

    cout << "\nProcessed: " << orders_completed.load()
        << ", delivered: " << orders_delivered.load()
        << " (expected " << NUM_ORDERS << ")\n";
    cout << "Elapsed: " << ms << " ms\n";

    return 0;
}*/
