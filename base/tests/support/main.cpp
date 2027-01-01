#include "check.hpp"

#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace {

int failures;

/* Made on first use, as the tests of other files are added before main starts. */
std::vector<void (*)()> &tests() {
    static std::vector<void (*)()> all;
    return all;
}

std::map<std::string, void (*)()> &commands() {
    static std::map<std::string, void (*)()> all;
    return all;
}

/* In a process of its own, as all tests use the same fake game. */
bool startBlock(size_t first, size_t count) {
    const pid_t process = fork();
    if (process == 0) {
        for (size_t i = first; i < std::min(first + count, tests().size()); i++) {
            tests()[i]();
        }
        std::cout.flush();
        std::_Exit(failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
    }
    return process > 0;
}

/* As many blocks at once as the computer has cores. The blocks are the same on every computer. */
bool runAll() {
    constexpr size_t testsPerBlock = 30;
    const size_t most = std::max(1U, std::thread::hardware_concurrency());
    bool isGood = true;
    size_t running = 0;
    const auto finishOne = [&] {
        int status = 0;
        isGood = wait(&status) > 0 && status == 0 && isGood;
        running--;
    };
    for (size_t first = 0; first < tests().size(); first += testsPerBlock) {
        if (running == most) {
            finishOne();
        }
        if (startBlock(first, testsPerBlock)) {
            running++;
        } else {
            isGood = false;
        }
    }
    while (running > 0) {
        finishOne();
    }
    return isGood;
}

} // namespace

bool check::addCommand(const std::string &word, void (*run)()) {
    commands()[word] = run;
    return true;
}

bool check::add(void (*test)()) {
    tests().push_back(test);
    return true;
}

void check::fail(const char *file, int line, const std::string &message) {
    std::cout << file << ':' << line << ": " << message << '\n';
    failures++;
}

int main(int count, char **arguments) {
    if (count > 1) {
        const auto command = commands().find(arguments[1]);
        if (command == commands().end()) {
            std::cout << arguments[0] << ": " << arguments[1] << " is not known\n";
            return 1;
        }
        command->second();
        return 0;
    }
    if (!runAll()) {
        std::cout << arguments[0] << ": some of the " << tests().size() << " tests failed\n";
        return 1;
    }
    std::cout << arguments[0] << ": " << tests().size() << " tests passed\n";
    return 0;
}
