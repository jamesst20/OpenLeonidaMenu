#include "ol_loader/kstuff.hpp"

#include <array>
#include <cerrno>

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ol_loader/log.hpp"

namespace ol::loader::kstuff {

namespace {

enum Call : uint32_t {
    Close = 6,
    GetProcessId = 20,
    Unmap = 73,
    Protect = 74,
    Wire = 203,
    Map = 477,
    OpenShared = 482,
};

struct Result {
    uint64_t value = 0;
    int error = 0;
};

Result systemCall(uint64_t number, uint64_t a, uint64_t b, uint64_t c) {
    register uint64_t r10 __asm__("r10") = 0;
    register uint64_t r8 __asm__("r8") = 0;
    register uint64_t r9 __asm__("r9") = 0;
    uint64_t value = 0;
    uint8_t failed = 0;
    __asm__ __volatile__("syscall"
                         : "=a"(value), "=@ccc"(failed), "+r"(r10), "+r"(r8), "+r"(r9)
                         : "a"(number), "D"(a), "S"(b), "d"(c)
                         : "rcx", "r11", "memory");
    return {.value = value, .error = failed ? static_cast<int>(value) : 0};
}

/* From kstuff-lite, uelf/kekcall.c: another process makes the call with these arguments. */
Result callIn(pid_t process, Call call, std::array<uint64_t, 6> arguments) {
    constexpr uint64_t remoteCall = 0x500000027;
    return systemCall(remoteCall, static_cast<uint32_t>(process), call, reinterpret_cast<uint64_t>(arguments.data()));
}

/* An address that a map call may return. */
bool isMapped(const Result &result) {
    constexpr uint64_t lowest = 0x10000;
    constexpr uint64_t highest = 0x800000000000;
    return result.error == 0 && result.value >= lowest && result.value < highest && result.value % pageSize == 0;
}

} // namespace

bool isAvailable() {
    /* Without kstuff the system takes this for getppid, which is not 0. */
    constexpr uint64_t check = 0xffffffff00000027;
    const Result answer = systemCall(check, 0, 0, 0);
    if (answer.error != 0 || answer.value != 0) {
        return false;
    }
    const Result id = callIn(getpid(), GetProcessId, {});
    return id.error == 0 && id.value == static_cast<uint64_t>(getpid());
}

std::optional<uint64_t> allocate(pid_t process, size_t size) {
    const Result memory = callIn(
        process, Map, {0, wholePages(size), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, static_cast<uint64_t>(-1)});
    if (!isMapped(memory)) {
        log("kstuff: no memory in pid ", process, ": error ", memory.error, ", ", Hex{memory.value});
        return std::nullopt;
    }
    /* Only pages that are there can be written through their physical address. */
    if (!wire(process, memory.value, size)) {
        release(process, memory.value, size);
        return std::nullopt;
    }
    return memory.value;
}

bool release(pid_t process, uint64_t address, size_t size) {
    return callIn(process, Unmap, {address, wholePages(size)}).error == 0;
}

bool protect(pid_t process, uint64_t address, size_t size, int protection) {
    const Result result = callIn(process, Protect, {address, wholePages(size), static_cast<uint64_t>(protection)});
    if (result.error != 0) {
        log("kstuff: could not protect ", Hex{address}, " with ", protection, ": error ", result.error);
    }
    return result.error == 0;
}

bool wire(pid_t process, uint64_t address, size_t size) {
    const Result result = callIn(process, Wire, {address, wholePages(size)});
    if (result.error != 0) {
        log("kstuff: could not wire ", Hex{address}, ": error ", result.error);
    }
    return result.error == 0;
}

std::optional<SharedMemory> SharedMemory::create(size_t size) {
    static int count;
    char text[64];
    TextWriter(text).append("/openleonida_", int{getpid()}, "_", count++);
    const std::string name = text;
    size = wholePages(size);
    const int file = shm_open(name.c_str(), O_RDWR | O_CREAT | O_EXCL, 0666);
    if (file < 0) {
        log("kstuff: no shared memory: error ", errno);
        return std::nullopt;
    }
    fchmod(file, 0666); /* the game runs as another user */
    void *data = MAP_FAILED;
    if (ftruncate(file, static_cast<off_t>(size)) == 0) {
        data = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    }
    close(file);
    if (data == MAP_FAILED) {
        log("kstuff: could not map the shared memory: error ", errno);
        shm_unlink(name.c_str());
        return std::nullopt;
    }
    return SharedMemory(name, static_cast<uint8_t *>(data), size);
}

std::optional<uint64_t> SharedMemory::mapInto(pid_t process) const {
    const Result file = callIn(process, OpenShared, {reinterpret_cast<uint64_t>(name_.c_str()), O_RDWR});
    constexpr uint64_t mostFiles = 0xffff;
    if (file.error != 0 || file.value > mostFiles) {
        log("kstuff: pid ", process, " cannot open the shared memory: error ", file.error);
        return std::nullopt;
    }
    const Result memory = callIn(process, Map, {0, size_, PROT_READ | PROT_WRITE, MAP_SHARED, file.value});
    callIn(process, Close, {file.value});
    if (!isMapped(memory)) {
        log("kstuff: pid ", process, " cannot map the shared memory: error ", memory.error);
        return std::nullopt;
    }
    return memory.value;
}

void SharedMemory::unlinkName() const {
    shm_unlink(name_.c_str());
}

} // namespace ol::loader::kstuff
