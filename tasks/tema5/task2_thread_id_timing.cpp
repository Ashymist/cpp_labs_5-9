#include <iostream>
#include <thread>
#include <vector>
#include <chrono>
#include <sstream>
#include <stdexcept>
#include <cstdlib>
#include <map>
#include <mutex>
#include <numeric>
#include <random>

std::mutex cout_mtx;

struct ThreadResult {
    std::thread::id thread_id;
    long long       elapsed_ms;
};

void thread_task(int thread_num,
                 std::map<int, ThreadResult>& results,
                 std::mutex& res_mtx) {
    auto start = std::chrono::steady_clock::now();

    std::thread::id my_id_1 = std::this_thread::get_id();

    long long sum = 0;
    int N = 1000000 + thread_num * 500000;
    for (int i = 1; i <= N; ++i) {
        sum += (long long)i * i;
    }

    auto finish = std::chrono::steady_clock::now();
    long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(finish - start).count();

    std::thread::id my_id_2 = my_id_1;

    {
        std::lock_guard<std::mutex> lock(res_mtx);
        results[thread_num] = {my_id_2, ms};
    }

    {
        std::lock_guard<std::mutex> lock(cout_mtx);
        std::cout << "[Поток " << thread_num << "]"
                  << " id (способ 1): " << my_id_1
                  << " | N=" << N
                  << " | сумма=" << sum
                  << " | время: " << ms << " мс" << std::endl;
    }
}

int main(int argc, char* argv[]) {
    int num_threads = 5;

    if (argc >= 2) {
        try {
            num_threads = std::stoi(argv[1]);
            if (num_threads <= 0 || num_threads > 64)
                throw std::out_of_range("Количество потоков должно быть от 1 до 64");
        } catch (const std::exception& e) {
            std::cerr << "Ошибка аргумента: " << e.what() << std::endl;
            return 1;
        }
    }

    std::cout << "Запускаем " << num_threads << " потоков...\n" << std::endl;

    std::vector<std::thread> threads;
    std::map<int, ThreadResult> results;
    std::mutex res_mtx;

    try {
        for (int i = 1; i <= num_threads; ++i) {
            threads.emplace_back(thread_task, i,
                                 std::ref(results), std::ref(res_mtx));
        }
    } catch (const std::system_error& e) {
        std::cerr << "Ошибка создания потока: " << e.what() << std::endl;
        for (auto& t : threads) if (t.joinable()) t.join();
        return 1;
    }

    for (auto& t : threads) t.join();

    std::cout << "\n--- Итоговый отчёт (Способ 2: std::thread::id объекты) ---" << std::endl;
    for (auto& [num, res] : results) {
        std::cout << "Поток " << num
                  << " | id: " << res.thread_id
                  << " | время: " << res.elapsed_ms << " мс" << std::endl;
    }

    return 0;
}
