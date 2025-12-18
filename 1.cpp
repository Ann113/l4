#include <iostream>
#include <thread>
#include <random>
#include <chrono>
#include <string>
#include <mutex>
#include <vector>
#include <barrier>
#include <atomic>
#include <condition_variable>
#include <semaphore>
#include <format>
#include <benchmark/benchmark.h>

using namespace std;
using namespace std::chrono;  

// Конфигурация
const int NUM_THREADS = 10;
const int CHARS_PER_THREAD = 50;
const int OUTPUT_WIDTH = 100;

//Реализация различных примитивов

// 1. Mutex
class MutexSolution {
private:
    mutex mtx;
public:
    void process(int id, string& result) {
        lock_guard<mutex> lock(mtx);
        // Критическая секция
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> dis(32, 126);
        
        for(int i = 0; i < CHARS_PER_THREAD; i++) {
            result += static_cast<char>(dis(gen));
        }
    }
};

// 2. Semaphore
class SemaphoreSolution {
private:
    counting_semaphore<1> sem{1};
public:
    void process(int id, string& result) {
        sem.acquire();
        // Критическая секция
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> dis(32, 126);
        
        for(int i = 0; i < CHARS_PER_THREAD; i++) {
            result += static_cast<char>(dis(gen));
        }
        sem.release();
    }
};

// 3. Barrier (для синхронизации старта гонки)
class BarrierSolution {
private:
    barrier<>* bar;
public:
    BarrierSolution(int thread_count) {
        bar = new barrier<>(thread_count);
    }
    
    ~BarrierSolution() {
        delete bar;
    }
    
    void process(int id, string& result) {
        // Ждем старта всех потоков
        bar->arrive_and_wait();
        
        // Гонка без синхронизации
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> dis(32, 126);
        
        for(int i = 0; i < CHARS_PER_THREAD; i++) {
            result += static_cast<char>(dis(gen));
        }
    }
};

// 4. SpinLock
class SpinLock {
private:
    atomic_flag flag = ATOMIC_FLAG_INIT;
public:
    void lock() {
        while(flag.test_and_set(memory_order_acquire)) {}
    }
    
    void unlock() {
        flag.clear(memory_order_release);
    }
};

class SpinLockSolution {
private:
    SpinLock spinlock;
public:
    void process(int id, string& result) {
        spinlock.lock();
        // Критическая секция
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> dis(32, 126);
        
        for(int i = 0; i < CHARS_PER_THREAD; i++) {
            result += static_cast<char>(dis(gen));
        }
        spinlock.unlock();
    }
};

// 5. SpinWait
class SpinWait {
private:
    atomic<bool> locked{false};
public:
    void lock() {
        bool expected = false;
        while(!locked.compare_exchange_weak(expected, true, 
              memory_order_acquire, memory_order_relaxed)) {
            expected = false;
            this_thread::yield(); // Уступаем процессор
        }
    }
    
    void unlock() {
        locked.store(false, memory_order_release);
    }
};

class SpinWaitSolution {
private:
    SpinWait spinwait;
public:
    void process(int id, string& result) {
        spinwait.lock();
        // Критическая секция
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> dis(32, 126);
        
        for(int i = 0; i < CHARS_PER_THREAD; i++) {
            result += static_cast<char>(dis(gen));
        }
        spinwait.unlock();
    }
};

// 6. Monitor (условная переменная + мьютекс)
class Monitor {
private:
    mutex mtx;
    condition_variable cv;
    bool is_locked = false;
public:
    void enter() {
        unique_lock<mutex> lock(mtx);
        cv.wait(lock, [this](){ return !is_locked; });
        is_locked = true;
    }
    
    void exit() {
        lock_guard<mutex> lock(mtx);
        is_locked = false;
        cv.notify_one();
    }
};

class MonitorSolution {
private:
    Monitor monitor;
public:
    void process(int id, string& result) {
        monitor.enter();
        // Критическая секция
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> dis(32, 126);
        
        for(int i = 0; i < CHARS_PER_THREAD; i++) {
            result += static_cast<char>(dis(gen));
        }
        monitor.exit();
    }
};

//Функции для тестирования

template<typename SolutionType>
void testSolution(const string& name) {
    vector<thread> threads;
    vector<string> results(NUM_THREADS);
    SolutionType solution;
    
    auto start = high_resolution_clock::now();
    
    // Создаем потоки
    for(int i = 0; i < NUM_THREADS; i++) {
        threads.emplace_back([&solution, i, &results]() {
            solution.process(i, results[i]);
        });
    }
    
    // Ждем завершения
    for(auto& t : threads) {
        t.join();
    }
    
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<microseconds>(end - start);
    
    cout << name << ": " << duration.count() << " мкс" << endl;
}

//Benchmark

template<typename SolutionType>
static void BM_Solution(benchmark::State& state) {
    for(auto _ : state) {
        vector<thread> threads;
        vector<string> results(NUM_THREADS);
        SolutionType solution;
        
        for(int i = 0; i < NUM_THREADS; i++) {
            threads.emplace_back([&solution, i, &results]() {
                solution.process(i, results[i]);
            });
        }
        
        for(auto& t : threads) {
            t.join();
        }
    }
}

// Регистрация бенчмарков
BENCHMARK_TEMPLATE(BM_Solution, MutexSolution);
BENCHMARK_TEMPLATE(BM_Solution, SemaphoreSolution);
BENCHMARK_TEMPLATE(BM_Solution, SpinLockSolution);
BENCHMARK_TEMPLATE(BM_Solution, SpinWaitSolution);
BENCHMARK_TEMPLATE(BM_Solution, MonitorSolution);


int main() {
    cout << "Сравнение примитивов синхронизации" << endl;
    cout << "Количество потоков: " << NUM_THREADS << endl;
    cout << "Символов на поток: " << CHARS_PER_THREAD << endl;
    
    // Тестируем каждый примитив
    testSolution<MutexSolution>("Mutex");
    testSolution<SemaphoreSolution>("Semaphore");
    
    // Для Barrier нужна специальная обработка
    cout << "Barrier: ";
    {
        vector<thread> threads;
        vector<string> results(NUM_THREADS);
        auto bar = make_unique<barrier<>>(NUM_THREADS);
        
        auto start = high_resolution_clock::now();
        
        for(int i = 0; i < NUM_THREADS; i++) {
            threads.emplace_back([&bar, i, &results]() {
                bar->arrive_and_wait(); // Старт одновременно
                
                random_device rd;
                mt19937 gen(rd());
                uniform_int_distribution<> dis(32, 126);
                
                for(int j = 0; j < CHARS_PER_THREAD; j++) {
                    results[i] += static_cast<char>(dis(gen));
                }
            });
        }
        
        for(auto& t : threads) {
            t.join();
        }
        
        auto end = high_resolution_clock::now();
        auto duration = duration_cast<microseconds>(end - start);
        cout << duration.count() << " мкс" << endl;
    }
    
    testSolution<SpinLockSolution>("SpinLock");
    testSolution<SpinWaitSolution>("SpinWait");
    testSolution<MonitorSolution>("Monitor");
    
    cout << "\nЗапуск детальных бенчмарков" << endl;
    benchmark::Initialize(nullptr, nullptr);
    benchmark::RunSpecifiedBenchmarks();
    
    return 0;
}