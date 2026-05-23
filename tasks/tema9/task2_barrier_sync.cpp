#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <vector>
#include <numeric>
#include <chrono>
#include <algorithm>
#include <atomic>

class Barrier {
public:
    explicit Barrier(int count) : total_(count), waiting_(0), generation_(0) {}

    void arrive_and_wait() {
        std::unique_lock<std::mutex> lock(mtx_);
        int gen = generation_;

        if (++waiting_ == total_) {

            ++generation_;
            waiting_ = 0;
            cv_.notify_all();
        } else {

            cv_.wait(lock, [this, gen] { return generation_ != gen; });
        }
    }

private:
    std::mutex              mtx_;
    std::condition_variable cv_;
    int                     total_;
    int                     waiting_;
    int                     generation_;
};

class ParallelArrayProcessor {
public:
    ParallelArrayProcessor(int size, int num_threads)
        : data_(size), result_(size, 0),
          num_threads_(num_threads), barrier_(num_threads) {

        std::iota(data_.begin(), data_.end(), 1);
    }

    void init_barrier() {
        std::cout << "Барьер инициализирован для " << num_threads_ << " потоков" << std::endl;
    }

    void start_threads() {
        std::vector<std::thread> threads;
        for (int i = 0; i < num_threads_; ++i) {
            threads.emplace_back(&ParallelArrayProcessor::worker, this, i);
        }
        for (auto& t : threads) t.join();
    }

    void print_results() const {
        std::cout << "\n-- Итоговый массив (первые 20 элементов)" << std::endl;
        for (int i = 0; i < std::min(20, (int)result_.size()); ++i) {
            std::cout << result_[i] << " ";
        }
        std::cout << "..." << std::endl;

        long long sum = std::accumulate(result_.begin(), result_.end(), 0LL);
        std::cout << "Сумма результата: " << sum << std::endl;
    }

private:
    std::vector<int>    data_;
    std::vector<long long> result_;
    int                 num_threads_;
    Barrier             barrier_;
    std::mutex          cout_mtx_;

    void log(const std::string& msg) {
        std::lock_guard<std::mutex> lock(cout_mtx_);
        std::cout << msg << std::endl;
    }

    void worker(int id) {
        int n = data_.size();
        int chunk = n / num_threads_;
        int start = id * chunk;
        int end   = (id == num_threads_ - 1) ? n : start + chunk;

        for (int i = start; i < end; ++i) {
            result_[i] = (long long)data_[i] * data_[i];
        }
        log("Поток " + std::to_string(id + 1) + " завершил ФАЗУ 1 (квадраты, индексы "
            + std::to_string(start) + ".." + std::to_string(end - 1) + ")");

        barrier_.arrive_and_wait();

        long long local_max = *std::max_element(result_.begin(), result_.end());
        (void)local_max;

        for (int i = start; i < end; ++i) {

            result_[i] *= 2;
        }
        log("Поток " + std::to_string(id + 1) + " завершил ФАЗУ 2 (умножение *2)");

        barrier_.arrive_and_wait();

        for (int i = start; i < end; ++i) {
            result_[i] += id;
        }
        log("Поток " + std::to_string(id + 1) + " завершил ФАЗУ 3 (финальная обработка)");
    }
};

int main() {
    const int ARRAY_SIZE  = 1000;
    const int NUM_THREADS = 4;

    std::cout << "-- Барьерная синхронизация потоков" << std::endl;
    std::cout << "Массив: " << ARRAY_SIZE << " элементов, "
              << NUM_THREADS << " потоков, 3 фазы обработки" << std::endl;
    std::cout << std::string(50, '-') << std::endl;

    ParallelArrayProcessor processor(ARRAY_SIZE, NUM_THREADS);
    processor.init_barrier();

    std::cout << "\nЗапускаем потоки..." << std::endl;
    processor.start_threads();

    processor.print_results();

    std::cout << "\nВсе потоки синхронизированы через барьер после каждой фазы." << std::endl;
    return 0;
}
