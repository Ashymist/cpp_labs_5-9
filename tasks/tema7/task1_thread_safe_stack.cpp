#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <stack>
#include <memory>
#include <stdexcept>
#include <chrono>

template<typename T>
class ThreadSafeStack {
public:
    ThreadSafeStack() = default;

    ThreadSafeStack(const ThreadSafeStack&) = delete;
    ThreadSafeStack& operator=(const ThreadSafeStack&) = delete;

    void push(T value) {
        std::lock_guard<std::mutex> lock(mtx_);
        data_.push(std::move(value));
        cv_.notify_one();
    }

    T pop() {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this] { return !data_.empty(); });
        T value = std::move(data_.top());
        data_.pop();
        return value;
    }

    std::shared_ptr<T> try_pop() {
        std::lock_guard<std::mutex> lock(mtx_);
        if (data_.empty()) return nullptr;
        auto result = std::make_shared<T>(std::move(data_.top()));
        data_.pop();
        return result;
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return data_.empty();
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return data_.size();
    }

private:
    mutable std::mutex      mtx_;
    std::condition_variable cv_;
    std::stack<T>           data_;
};

ThreadSafeStack<int> stack;

void producer(int id, int count) {
    for (int i = 0; i < count; ++i) {
        int val = id * 100 + i;
        stack.push(val);
        std::cout << "[Продюсер " << id << "] push(" << val << ")" << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

void consumer(int id, int count) {
    for (int i = 0; i < count; ++i) {
        int val = stack.pop();
        std::cout << "[Потребитель " << id << "] pop() = " << val << std::endl;
    }
}

int main() {
    std::cout << "=== ThreadSafeStack: 2 продюсера, 2 потребителя ===" << std::endl;

    std::thread p1(producer, 1, 5);
    std::thread p2(producer, 2, 5);
    std::thread c1(consumer, 1, 5);
    std::thread c2(consumer, 2, 5);

    p1.join(); p2.join();
    c1.join(); c2.join();

    std::cout << "\nСтек пуст: " << (stack.empty() ? "Да" : "Нет") << std::endl;
    std::cout << "Размер стека: " << stack.size() << std::endl;

    return 0;
}
