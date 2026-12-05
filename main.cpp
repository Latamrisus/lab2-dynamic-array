#include "Array.h"

#include <iostream>

int main() {
    Array<int> numbers;
    for (int number = 1; number <= 10; ++number) {
        numbers.insert(number);
    }

    for (int index = 0; index < numbers.size(); ++index) {
        numbers[index] *= 2;
    }

    for (auto iterator = numbers.iterator(); iterator.hasNext(); iterator.next()) {
        std::cout << iterator.get() << '\n';
    }
}
