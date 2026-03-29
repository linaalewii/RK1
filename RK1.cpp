#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>


using namespace std;
namespace {
    const int NUM_ITEMS = 8;
    atomic<int> assembled{ 0 };
    atomic<int> painted{ 0 };
    atomic<int> packed{ 0 };
    mutex mtx_paint;
    mutex mtx_pack;
    condition_variable cv_paint;
    condition_variable cv_pack;
    void stage_assembly(int item) {
        this_thread::sleep_for(chrono::milliseconds(50 + item * 10));
    }
    void stage_paint(int item) {
        this_thread::sleep_for(chrono::milliseconds(40 + item * 8));
    }
    void stage_pack(int item) {
        this_thread::sleep_for(chrono::milliseconds(30 + item * 5));
    }
    void thread_assembly() {
        for (int i = 0; i < NUM_ITEMS; ++i) {
            cout << "[assembly] part/machine " << i << " — work...\n";
            stage_assembly(i);
            assembled.fetch_add(1, memory_order_release);
            cout << "[assembly] " << i << " ready (total collected: " << assembled.load() << ")\n";
            cv_paint.notify_all();
        }
    }
    void thread_paint() {
        for (int i = 0; i < NUM_ITEMS; ++i) {
            unique_lock<mutex> lk(mtx_paint);
            cv_paint.wait(lk, [i] { return assembled.load(memory_order_acquire) > i; });
            cout << "[painting]   " << i << " — work...\n";
            stage_paint(i);
            painted.fetch_add(1, memory_order_release);
            cout << "[painting]  " << i << " ready (total painted: " << painted.load() << ")\n";
            lk.unlock();
            cv_pack.notify_all();
        }
    }
    void thread_packaging() {
        for (int i = 0; i < NUM_ITEMS; ++i) {
            unique_lock<mutex> lk(mtx_pack);
            cv_pack.wait(lk, [i] { return painted.load(memory_order_acquire) > i; });
            cout << "[package]   " << i << " — work...\n";
            stage_pack(i);
            packed.fetch_add(1, memory_order_release);
            cout << "[package]   " << i << " ready (total packed: " << packed.load() << ")\n";
        }
    }
} 


int main() {
   
    cout << "Line: assembly → painting → packaging (" << NUM_ITEMS << " products) \n\n";
    auto t0 = chrono::high_resolution_clock::now();
    thread t1(thread_assembly);
    thread t2(thread_paint);
    thread t3(thread_packaging);
    t1.join();
    t2.join();
    t3.join();
    auto t1_end = chrono::high_resolution_clock::now();
    auto ms = chrono::duration_cast<chrono::milliseconds>(t1_end - t0).count();
    cout << "\nTotal: collected=" << assembled.load()
        << ", painted=" << painted.load()
        << ", packed=" << packed.load() << "\n";
    cout << "Line time: " << ms << " ms\n";
    return 0;
}
