#include <iostream>
#include <thread>
#include <atomic>
#include <vector>

std::atomic<int> atomic_counter(0);
int              unsafe_counter = 0;

void increment_counters(int n) {
    for (int i = 0; i < n; ++i) {
        atomic_counter.fetch_add(1, std::memory_order_relaxed);
        ++unsafe_counter;
    }
}

std::atomic_flag spinlock = ATOMIC_FLAG_INIT;
int protected_value = 0;

void spin_increment(int n) {
    for (int i = 0; i < n; ++i) {

        while (spinlock.test_and_set(std::memory_order_acquire)) {}
        ++protected_value;
        spinlock.clear(std::memory_order_release);
    }
}

std::atomic<int> atomic_max(0);

void update_max(int value) {
    int current = atomic_max.load(std::memory_order_relaxed);

    while (value > current &&
           !atomic_max.compare_exchange_weak(current, value,
                                             std::memory_order_release,
                                             std::memory_order_relaxed)) {

    }
}

void max_writer(std::vector<int> values) {
    for (int v : values) update_max(v);
}

int main() {
    const int THREADS = 8;
    const int OPS_PER_THREAD = 100000;

    std::cout << "-- Пример 1: Атомарный счётчик" << std::endl;
    {
        std::vector<std::thread> threads;
        for (int i = 0; i < THREADS; ++i)
            threads.emplace_back(increment_counters, OPS_PER_THREAD);
        for (auto& t : threads) t.join();
    }
    std::cout << "Атомарный счётчик: " << atomic_counter.load() << std::endl;
    std::cout << "Небезопасный счётчик: " << unsafe_counter
              << " (ожидалось: " << THREADS * OPS_PER_THREAD << ")" << std::endl;

    std::cout << "\n-- Пример 2: Спин-лок" << std::endl;
    {
        std::vector<std::thread> threads;
        for (int i = 0; i < THREADS; ++i)
            threads.emplace_back(spin_increment, OPS_PER_THREAD);
        for (auto& t : threads) t.join();
    }
    std::cout << "Защищённое значение: " << protected_value
              << " (ожидалось: " << THREADS * OPS_PER_THREAD << ")" << std::endl;

    std::cout << "\n-- Пример 3: CAS — атомарный максимум" << std::endl;
    {
        std::vector<std::thread> threads;
        threads.emplace_back(max_writer, std::vector<int>{10, 50, 30, 99, 2});
        threads.emplace_back(max_writer, std::vector<int>{88, 77, 11, 55, 100});
        threads.emplace_back(max_writer, std::vector<int>{1,  200, 15, 42, 7});
        for (auto& t : threads) t.join();
    }
    std::cout << "Максимальное значение: " << atomic_max.load()
              << " (ожидалось: 200)" << std::endl;

    std::cout << "\nПояснение по модели памяти C++:" << std::endl;
    std::cout << " - memory_order_relaxed: нет гарантий порядка (только атомарность)" << std::endl;
    std::cout << " - memory_order_acquire: все последующие чтения видят записи до release" << std::endl;
    std::cout << " - memory_order_release: все предыдущие записи видны после acquire" << std::endl;
    std::cout << " - memory_order_seq_cst: полный порядок (по умолчанию)" << std::endl;

    return 0;
}
