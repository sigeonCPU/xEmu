#pragma once
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace xemu::test {
inline void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template<class Action>
void check_out_of_range(Action action) {
    try {
        action();
    } catch (const std::out_of_range&) {
        return;
    }
    throw std::runtime_error("expected std::out_of_range");
}

class Suite {
public:
    template<class Test>
    void scenario(std::string_view name, Test test) {
        ++count_;
        try {
            test();
            std::cout << "PASS " << name << '\n';
        } catch (const std::exception& error) {
            ++failed_;
            std::cerr << "FAIL " << name << ": " << error.what() << '\n';
        }
    }

    [[nodiscard]] int result() const {
        std::cout << count_ - failed_ << '/' << count_ << " scenarios passed\n";
        return failed_ == 0 ? 0 : 1;
    }

private:
    int count_ = 0;
    int failed_ = 0;
};
}
