#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <chrono>

template<typename T>
class ParallelQueue {
private:
    struct Node {
        std::shared_ptr<T> data;
        std::unique_ptr<Node> next;
        Node() = default;
    };

    std::mutex head_mtx_;
    std::mutex tail_mtx_;
    std::condition_variable cv_;
    std::unique_ptr<Node> head_;
    Node* tail_;

    Node* get_tail() {
        std::lock_guard<std::mutex> lock(tail_mtx_);
        return tail_;
    }

    std::unique_ptr<Node> pop_head() {
        std::unique_lock<std::mutex> lock(head_mtx_);
        cv_.wait(lock, [this] { return head_.get() != get_tail(); });

        std::unique_ptr<Node> old_head = std::move(head_);
        head_ = std::move(old_head->next);
        return old_head;
    }

    std::unique_ptr<Node> try_pop_head() {
        std::lock_guard<std::mutex> lock(head_mtx_);
        if (head_.get() == get_tail()) return nullptr;
        std::unique_ptr<Node> old_head = std::move(head_);
        head_ = std::move(old_head->next);
        return old_head;
    }

public:
    ParallelQueue() : head_(std::make_unique<Node>()), tail_(head_.get()) {}

    ParallelQueue(const ParallelQueue&) = delete;
    ParallelQueue& operator=(const ParallelQueue&) = delete;

    void push(T value) {
        auto new_data = std::make_shared<T>(std::move(value));
        auto new_node = std::make_unique<Node>();
        Node* const new_tail = new_node.get();

        {
            std::lock_guard<std::mutex> lock(tail_mtx_);
            tail_->data = new_data;
            tail_->next = std::move(new_node);
            tail_ = new_tail;
        }
        cv_.notify_one();
    }

    std::shared_ptr<T> pop() {
        std::unique_ptr<Node> old_head = pop_head();
        return old_head->data;
    }

    std::shared_ptr<T> try_pop() {
        std::unique_ptr<Node> old_head = try_pop_head();
        return old_head ? old_head->data : nullptr;
    }

    bool empty() {
        std::lock_guard<std::mutex> lock(head_mtx_);
        return head_.get() == get_tail();
    }
};

ParallelQueue<std::string> queue;
std::mutex cout_mtx;

void producer(int id, int count) {
    for (int i = 0; i < count; ++i) {
        std::string msg = "Сообщение-" + std::to_string(id) + "-" + std::to_string(i);
        queue.push(msg);
        {
            std::lock_guard<std::mutex> lock(cout_mtx);
            std::cout << "[Продюсер " << id << "] push: " << msg << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
}

void consumer(int id, int count) {
    for (int i = 0; i < count; ++i) {
        auto item = queue.pop();
        {
            std::lock_guard<std::mutex> lock(cout_mtx);
            std::cout << "[Потребитель " << id << "] pop: " << *item << std::endl;
        }
    }
}

int main() {
    std::cout << "=== ParallelQueue: мелкогранулярные блокировки ===" << std::endl;
    std::cout << "Отдельные мьютексы для head и tail, фиктивный узел" << std::endl;
    std::cout << std::string(50, '-') << std::endl;

    std::thread p1(producer, 1, 4);
    std::thread p2(producer, 2, 4);
    std::thread c1(consumer, 1, 4);
    std::thread c2(consumer, 2, 4);

    p1.join(); p2.join();
    c1.join(); c2.join();

    std::cout << std::string(50, '-') << std::endl;
    std::cout << "Очередь пуста: " << (queue.empty() ? "Да" : "Нет") << std::endl;

    return 0;
}
