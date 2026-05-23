#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <numeric>

std::mutex cout_mtx;
std::mutex result_mtx;

long long global_sum = 0;

void process_chunk(int thread_id,
                   const std::vector<int>& data,
                   int start, int end) {

    long long local_sum = std::accumulate(data.begin() + start,
                                          data.begin() + end, 0LL);

    {
        std::lock_guard<std::mutex> lock(result_mtx);
        global_sum += local_sum;
    }

    {
        std::lock_guard<std::mutex> lock(cout_mtx);
        std::cout << "Поток " << thread_id
                  << " обработал индексы [" << start << ", " << end - 1 << "]"
                  << ", локальная сумма = " << local_sum << std::endl;
    }
}

int main() {
    const int N = 100;
    const int NUM_THREADS = 5;

    std::vector<int> data(N);
    std::iota(data.begin(), data.end(), 1);

    int chunk = N / NUM_THREADS;
    std::vector<std::thread> threads;

    for (int i = 0; i < NUM_THREADS; ++i) {
        int start = i * chunk;
        int end   = (i == NUM_THREADS - 1) ? N : start + chunk;
        threads.emplace_back(process_chunk, i + 1, std::ref(data), start, end);
    }

    for (auto& t : threads) t.join();

    std::cout << "\nОбщая сумма (через мьютекс): " << global_sum << std::endl;
    std::cout << "Ожидаемая сумма (1..100): " << 100LL * 101 / 2 << std::endl;

    return 0;
}
