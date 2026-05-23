#include <iostream>
#include <thread>
#include <vector>
#include <atomic>
#include <stdexcept>
#include <chrono>

class IntArray {
public:
    explicit IntArray(size_t capacity)
        : capacity_(capacity), size_(0) {
        data_ = new std::atomic<int>[capacity];
        for (size_t i = 0; i < capacity; ++i)
            data_[i].store(0, std::memory_order_relaxed);
    }

    ~IntArray() { delete[] data_; }

    bool push_back(int value) {
        size_t pos = size_.fetch_add(1, std::memory_order_acq_rel);
        if (pos >= capacity_) {
            size_.fetch_sub(1, std::memory_order_relaxed);
            return false;
        }
        data_[pos].store(value, std::memory_order_release);
        return true;
    }

    int get(size_t index) const {
        if (index >= size_.load(std::memory_order_acquire))
            throw std::out_of_range("Индекс выходит за пределы массива");
        return data_[index].load(std::memory_order_acquire);
    }

    void set(size_t index, int value) {
        if (index >= size_.load(std::memory_order_acquire))
            throw std::out_of_range("Индекс выходит за пределы массива");
        data_[index].store(value, std::memory_order_release);
    }

    int add_to(size_t index, int delta) {
        if (index >= size_.load(std::memory_order_acquire))
            throw std::out_of_range("Индекс выходит за пределы массива");
        return data_[index].fetch_add(delta, std::memory_order_acq_rel);
    }

    bool compare_exchange(size_t index, int& old_val, int new_val) {
        return data_[index].compare_exchange_strong(old_val, new_val,
                                                    std::memory_order_acq_rel,
                                                    std::memory_order_acquire);
    }

    size_t size() const { return size_.load(std::memory_order_acquire); }

    void print() const {
        size_t n = size();
        std::cout << "[";
        for (size_t i = 0; i < n; ++i) {
            std::cout << data_[i].load(std::memory_order_relaxed);
            if (i + 1 < n) std::cout << ", ";
        }
        std::cout << "]" << std::endl;
    }

private:
    size_t                capacity_;
    std::atomic<size_t>   size_;
    std::atomic<int>*     data_;
};

int main() {
    const int CAPACITY = 1000;
    const int THREADS  = 5;
    const int OPS_EACH = 100;

    IntArray arr(CAPACITY);

    std::cout << "-- IntArray: lock-free, атомарные операции" << std::endl;

    std::cout << "\n[Тест 1] Параллельное push_back из " << THREADS << " потоков..." << std::endl;
    {
        std::vector<std::thread> threads;
        for (int t = 0; t < THREADS; ++t) {
            threads.emplace_back([&arr, t]() {
                for (int i = 0; i < OPS_EACH; ++i)
                    arr.push_back(t * 1000 + i);
            });
        }
        for (auto& th : threads) th.join();
    }
    std::cout << "Размер массива: " << arr.size()
              << " (ожидалось: " << THREADS * OPS_EACH << ")" << std::endl;

    std::cout << "\n[Тест 2] Параллельное add_to(i, 1) из " << THREADS << " потоков..." << std::endl;
    {

        for (int i = 0; i < 10; ++i) arr.set(i, 0);

        std::vector<std::thread> threads;
        for (int t = 0; t < THREADS; ++t) {
            threads.emplace_back([&arr]() {
                for (int i = 0; i < 10; ++i)
                    arr.add_to(i, 1);
            });
        }
        for (auto& th : threads) th.join();
    }
    std::cout << "arr[0..9] после " << THREADS << " потоков (+1 каждый): ";
    for (int i = 0; i < 10; ++i) std::cout << arr.get(i) << " ";
    std::cout << "(ожидалось: каждый = " << THREADS << ")" << std::endl;

    std::cout << "\n[Тест 3] CAS: заменяем значение arr[0] с " << arr.get(0) << " на 999..." << std::endl;
    int expected = arr.get(0);
    bool ok = arr.compare_exchange(0, expected, 999);
    std::cout << "CAS " << (ok ? "успешен" : "не удался")
              << ", arr[0] = " << arr.get(0) << std::endl;

    return 0;
}
