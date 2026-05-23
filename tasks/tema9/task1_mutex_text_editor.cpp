#include <iostream>
#include <thread>
#include <mutex>
#include <vector>
#include <string>
#include <chrono>
#include <sstream>

class DocumentEditor {
public:
    explicit DocumentEditor(int num_sections)
        : sections_(num_sections, ""), section_mutexes_(num_sections) {}

    void init() {
        for (size_t i = 0; i < sections_.size(); ++i) {
            sections_[i] = "[Раздел " + std::to_string(i + 1) + ": пусто]";
        }
        std::cout << "Документ инициализирован (" << sections_.size() << " раздела)" << std::endl;
    }

    void start_editing(int num_threads) {
        std::vector<std::thread> threads;
        for (int i = 0; i < num_threads; ++i) {
            threads.emplace_back(&DocumentEditor::edit_section, this, i);
        }
        for (auto& t : threads) t.join();
    }

    void print_document() const {
        std::cout << "\n-- Содержимое документа" << std::endl;
        for (size_t i = 0; i < sections_.size(); ++i) {
            std::cout << sections_[i] << std::endl;
        }
    }

private:
    std::vector<std::string> sections_;
    std::vector<std::mutex>  section_mutexes_;

    void edit_section(int section_id) {

        std::lock_guard<std::mutex> lock(section_mutexes_[section_id]);

        std::this_thread::sleep_for(std::chrono::milliseconds(50 + section_id * 20));

        std::ostringstream oss;
        oss << "[Раздел " << section_id + 1 << ": "
            << "отредактировано потоком " << std::this_thread::get_id() << "]";
        sections_[section_id] = oss.str();

        {
            std::lock_guard<std::mutex> coutlock(cout_mtx_);
            std::cout << "Поток " << std::this_thread::get_id()
                      << " завершил редактирование раздела " << section_id + 1 << std::endl;
        }
    }

    mutable std::mutex cout_mtx_;
};

int main() {
    std::cout << "-- Параллельное редактирование текстового документа" << std::endl;
    std::cout << "Каждый раздел защищён своим мьютексом -> максимальный параллелизм" << std::endl;
    std::cout << std::string(55, '-') << std::endl;

    const int NUM_SECTIONS = 5;
    DocumentEditor editor(NUM_SECTIONS);

    editor.init();

    std::cout << "\nЗапускаем " << NUM_SECTIONS << " потоков редактирования..." << std::endl;
    editor.start_editing(NUM_SECTIONS);

    editor.print_document();
    return 0;
}
