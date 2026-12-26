#include "ol_loader/log.hpp"

#include <cstdio>

#include <ctime>

#include <sys/stat.h>
#include <unistd.h>

#include <ps5/klog.h>

#include "ol_version.hpp"

namespace ol::loader::detail {

namespace {

struct NotificationRequest {
    char unknown[45];
    char message[3075];
};

static_assert(sizeof(NotificationRequest) == 3120, "the request must match the system");

} // namespace

extern "C" int sceKernelSendNotificationRequest(int device, NotificationRequest *request, size_t size, int blocking);

/* Seconds since the first line. */
static double secondsSoFar() {
    static double first = -1;
    timespec now = {};
    clock_gettime(CLOCK_MONOTONIC, &now);
    const double seconds = static_cast<double>(now.tv_sec) + (static_cast<double>(now.tv_nsec) * 1e-9);
    first = first < 0 ? seconds : first;
    return seconds - first;
}

void logLine(const char *line) {
    klog_printf("%s\n", line);
    mkdir(files::folder, 0777);
    if (FILE *file = std::fopen(files::log, "a")) {
        std::fprintf(file, "%8.1f  %s\n", secondsSoFar(), line);
        std::fflush(file);
        fsync(fileno(file)); /* so that a crash of the console leaves it readable */
        std::fclose(file);
    }
}

void showNotification(const char *message) {
    static NotificationRequest request;
    TextWriter(request.message).append(version::menuName, " ", version::menu, "\n", message);
    sceKernelSendNotificationRequest(0, &request, sizeof request, 0);
}

} // namespace ol::loader::detail
