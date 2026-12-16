// SPDX-License-Identifier: Apache-2.0

#include <aidl/android/hardware/health/HealthInfo.h>
#include <android-base/properties.h>
#include <healthd/BatteryMonitor.h>
#include <cerrno>
#include <string_view>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

namespace {
constexpr int kMinimumCharge = 3;

bool readyToBoot(android::BatteryMonitor& monitor) {
    monitor.updateValues();
    const auto& info = monitor.getHealthInfo();
    return monitor.isChargerOnline() && info.batteryPresent &&
           info.batteryLevel >= kMinimumCharge && info.batteryLevel <= 100;
}
}  // namespace

int main(int argc, char** argv) {
    struct stat st;
    if (argc == 3 && std::string_view(argv[1]) == "--status") {
        // Normal boot and settings updates must never enter the charging loop.
        const char* status = "error";
        if (lstat(argv[2], &st) == 0) {
            if (S_ISREG(st.st_mode)) status = "1";
        } else if (errno == ENOENT) {
            status = "0";
        }
        return android::base::SetProperty("sys.lineage.charge_boot_status", status) ? 0 : 1;
    }
    if (argc != 2 || lstat(argv[1], &st) != 0 || !S_ISREG(st.st_mode)) {
        return 0;
    }

    // Leave unplug, power-key handling and the charge animation to the stock charger.
    healthd_config config = {};
    android::BatteryMonitor monitor;
    // BatteryMonitor discovers the battery paths only at init, not on update.
    for (int attempt = 0; attempt < 5; ++attempt) {
        monitor.init(&config);
        if (!config.batteryCapacityPath.isEmpty()) break;
        sleep(1);
    }
    if (config.batteryCapacityPath.isEmpty()) return 1;

    // Allow the fuel gauge to settle before acting on its initial reading.
    sleep(2);
    while (!readyToBoot(monitor)) {
        const timespec delay = {30, 0};
        if (clock_nanosleep(CLOCK_BOOTTIME_ALARM, 0, &delay, nullptr) != 0) {
            // Some kernels do not support wake alarms. Recheck at the next wake.
            sleep(delay.tv_sec);
        }
    }

    // Follow the same boot path as a long power-key press in healthd.
    if (android::base::GetBoolProperty("ro.enable_boot_charger_mode", false)) {
        return android::base::SetProperty("sys.boot_from_charger_mode", "1") ? 0 : 1;
    }
    return reboot(RB_AUTOBOOT);
}
