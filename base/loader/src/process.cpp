#include "ol_loader/process.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <vector>

#include <sys/mman.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <unistd.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

#include "ol_loader/builds.hpp"
#include "ol_loader/files.hpp"

namespace ol::loader {

namespace {

struct AppInfo {
    uint32_t appId;
    uint64_t unknown1;
    uint32_t appType;
    char titleId[10];
    char unknown2[0x3c];
};

extern "C" int sceKernelGetAppInfo(pid_t pid, AppInfo *info);

/* The start of the page an address is on. */
constexpr uint64_t pageOf(uint64_t address) {
    return address & ~uint64_t{Process::pageSize - 1};
}

/* The kernel's records of some or all processes. */
std::vector<uint8_t> processRecords(int kind, pid_t id) {
    int query[] = {CTL_KERN, KERN_PROC, kind, id};
    size_t size = 0;
    if (sysctl(query, std::size(query), nullptr, &size, nullptr, 0) != 0 || size == 0) {
        return {};
    }
    std::vector<uint8_t> records(size + (size / 4)); /* more may start in the meantime */
    size = records.size();
    if (sysctl(query, std::size(query), records.data(), &size, nullptr, 0) != 0) {
        return {};
    }
    records.resize(size);
    return records;
}

bool isClosing(const kinfo_proc &process) {
    return process.ki_stat == SZOMB || (process.ki_flag & P_WEXIT) != 0;
}

/* Which of the titles a process is, or nullptr. */
const char *titleOf(pid_t id, const char *const *titleIds) {
    AppInfo info = {};
    if (sceKernelGetAppInfo(id, &info) != 0) {
        return nullptr;
    }
    const std::string_view text(reinterpret_cast<const char *>(&info), sizeof info);
    for (; *titleIds; titleIds++) {
        if (text.find(*titleIds) != std::string_view::npos) {
            return *titleIds;
        }
    }
    return nullptr;
}

uint64_t findFunction(pid_t id, const char *library, const char *name, const char *nid) {
    uint32_t handle = 0;
    if (kernel_dynlib_handle(id, library, &handle) != 0) {
        return 0;
    }
    intptr_t address = kernel_dynlib_dlsym(id, handle, name);
    if (address == 0 && nid) {
        address = kernel_dynlib_resolve(id, handle, nid);
    }
    return static_cast<uint64_t>(address);
}

/* Calls `copy` for the part of a range on each page. A range that spans mappings or crosses a guard then only fails on
 * the page that is really inaccessible. */
template <typename Copy> bool eachPage(uint64_t address, size_t size, Copy copy) {
    size_t done = 0;
    while (done < size) {
        const uint64_t at = address + done;
        const size_t part = std::min(size - done, static_cast<size_t>(pageOf(at) + Process::pageSize - at));
        if (!copy(static_cast<intptr_t>(at), done, part)) {
            return false;
        }
        done += part;
    }
    return true;
}

} // namespace

bool Process::isGone() const {
    const std::vector<uint8_t> records = processRecords(KERN_PROC_PID, id_);
    if (id_ <= 0 || records.size() < sizeof(kinfo_proc)) {
        return true;
    }
    const auto &process = *reinterpret_cast<const kinfo_proc *>(records.data());
    return process.ki_pid != id_ || isClosing(process);
}

uint64_t Process::base() const {
    return id_ > 0 ? static_cast<uint64_t>(kernel_dynlib_mapbase_addr(id_, 0)) : 0;
}

bool Process::readBytes(uint64_t address, std::span<uint8_t> out) const {
    return eachPage(address, out.size(), [&](intptr_t at, size_t done, size_t size) {
        return mdbg_copyout(id_, at, out.data() + done, size) == 0;
    });
}

std::vector<MemoryRange> Process::memory() const {
    const std::vector<uint8_t> records = processRecords(KERN_PROC_VMMAP, id_);
    std::vector<MemoryRange> ranges;
    constexpr size_t needed = offsetof(kinfo_vmentry, kve_end) + sizeof(uint64_t);
    for (size_t at = 0; at + needed <= records.size();) {
        const auto &entry = *reinterpret_cast<const kinfo_vmentry *>(records.data() + at);
        if (entry.kve_structsize < static_cast<int>(needed)) {
            break;
        }
        ranges.push_back({entry.kve_start, entry.kve_end});
        at += static_cast<size_t>(entry.kve_structsize);
    }
    return ranges;
}

uint64_t Process::readPointer(uint64_t address) const {
    constexpr uint64_t lowest = 0x10000;
    return address < lowest ? 0 : read<uint64_t>(address).value_or(0);
}

/* The debugger cannot write memory that was mapped a moment ago, as the core's is. The kernel's own copy can, and it
 * also works on the game's pages. */
bool Process::write(uint64_t address, Bytes bytes) const {
    return eachPage(address, bytes.size(), [&](intptr_t at, size_t done, size_t size) {
        const uint8_t *from = bytes.data() + done;
        return mdbg_copyin(id_, from, at, size) == 0 || kernel_proc_copyin(id_, from, at, size) == 0;
    });
}

bool Process::holds(uint64_t address, Bytes bytes) const {
    std::vector<uint8_t> now(bytes.size());
    return readBytes(address, now) && std::ranges::equal(now, bytes);
}

bool Process::writeVerified(uint64_t address, Bytes bytes) const {
    return write(address, bytes) && holds(address, bytes);
}

bool Process::patch(uint64_t address, Bytes bytes) const {
    if (writeVerified(address, bytes)) {
        return true;
    }
    const auto at = static_cast<intptr_t>(address);
    if (kernel_proc_copyin(id_, bytes.data(), at, bytes.size()) == 0 && holds(address, bytes)) {
        return true;
    }
    /* The last resort: the page at the end of the code dislikes it. */
    return patchOpened(address, bytes);
}

bool Process::patchOpened(uint64_t address, Bytes bytes) const {
    struct Page {
        intptr_t address;
        int protection;
    };
    std::vector<Page> opened;
    bool isOpen = true;
    for (uint64_t at = pageOf(address); at < address + bytes.size() && isOpen; at += pageSize) {
        const auto page = static_cast<intptr_t>(at);
        const int protection = kernel_get_vmem_protection(id_, page, 1);
        isOpen = protection >= 0 &&
                 kernel_set_vmem_protection(id_, page, pageSize, protection | PROT_READ | PROT_WRITE) == 0;
        if (isOpen) {
            opened.push_back({.address = page, .protection = protection});
        }
    }
    const bool isWritten = isOpen && writeVerified(address, bytes);
    for (const Page &page : opened) {
        kernel_set_vmem_protection(id_, page.address, pageSize, page.protection);
    }
    return isWritten;
}

/* The call can fail while the game changes its own memory, so it gets a few tries. */
bool Process::makeExecutable(uint64_t address, size_t size) const {
    constexpr int mostTries = 20;
    constexpr useconds_t pause = 50'000;
    for (int i = 0; i < mostTries; i++) {
        if (kernel_mprotect(id_, static_cast<intptr_t>(address), size, PROT_READ | PROT_WRITE | PROT_EXEC) == 0) {
            return true;
        }
        usleep(pause);
    }
    return false;
}

uint64_t Process::systemFunction(const char *name) const {
    for (const char *library : {"libkernel.sprx", "libkernel_sys.sprx", "libkernel_web.sprx"}) {
        if (const uint64_t address = findFunction(id_, library, name, nullptr)) {
            return address;
        }
    }
    return 0;
}

uint64_t Process::libraryFunction(const char *library, const char *name, const char *nid) const {
    return findFunction(id_, library, name, nid);
}

bool gainDebuggerRights() {
    constexpr uint64_t debugger = 0x4800000000010003;
    const pid_t self = getpid();
    if (kernel_get_ucred_authid(self) == debugger) {
        return true;
    }
    uint8_t everything[16];
    std::ranges::fill(everything, 0xff);
    return kernel_set_ucred_authid(self, debugger) == 0 && kernel_set_ucred_caps(self, everything) == 0;
}

std::optional<RunningTitle> findRunningTitle(const char *const *titleIds) {
    const std::vector<uint8_t> records = processRecords(KERN_PROC_PROC, 0);
    std::optional<RunningTitle> found;
    size_t at = 0;
    while (at + sizeof(kinfo_proc) <= records.size()) {
        const auto &process = *reinterpret_cast<const kinfo_proc *>(records.data() + at);
        if (process.ki_structsize <= 0) {
            break;
        }
        const bool isGame = std::string_view(process.ki_comm).find("eboot") != std::string_view::npos;
        const char *title = isGame && !isClosing(process) ? titleOf(process.ki_pid, titleIds) : nullptr;
        if (title) {
            found = {.process = Process(process.ki_pid), .title = title};
        }
        at += static_cast<size_t>(process.ki_structsize);
    }
    return found;
}

std::optional<std::string> installedVersion(const std::string &title) {
    const std::string path = "/system_data/priv/appmeta/" + title + "/param.json";
    const std::optional<std::string> text = readFile(path.c_str());
    return text ? jsonString(*text, "contentVersion") : std::nullopt;
}

} // namespace ol::loader
