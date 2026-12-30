// Local scratch-disk microbenchmark. Does not measure the Draw1 GUI.
#include "app/ScratchDiskManager.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTemporaryDir>

#include <algorithm>
#include <iostream>
#include <vector>

using namespace draw1;

static double percentile(std::vector<double> values, double fraction)
{
    std::sort(values.begin(), values.end());
    const auto index = static_cast<size_t>(fraction * static_cast<double>(values.size() - 1));
    return values[index];
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir root;
    if (!root.isValid()) {
        std::cerr << "Could not create a temporary scratch directory.\n";
        return 1;
    }

    ScratchDiskConfig config;
    config.roots = {root.path()};
    config.quotaBytes = 256ull * 1024 * 1024;
    config.minimumFreeBytes = 0;
    config.maximumBlobBytes = 64ull * 1024 * 1024;
    ScratchDiskManager manager;
    QString error;
    if (!manager.configure(config, &error) || !manager.createSession(&error)) {
        std::cerr << "Scratch setup failed: " << error.toStdString() << '\n';
        return 1;
    }

    constexpr int samples = 15;
    std::cout << "root=" << root.path().toStdString() << " samples=" << samples
              << " action=atomic write+SHA-256 verify+read+remove\n";
    for (const int sizeMiB : {1, 16, 64}) {
        const QByteArray payload(sizeMiB * 1024 * 1024, char(0x5a));
        std::vector<double> writeMs;
        std::vector<double> readMs;
        for (int i = 0; i < samples; ++i) {
            ScratchBlobRef ref;
            QElapsedTimer timer;
            timer.start();
            if (!manager.writeBlob(payload, &ref, &error)) {
                std::cerr << "Scratch write failed: " << error.toStdString() << '\n';
                return 1;
            }
            writeMs.push_back(double(timer.nsecsElapsed()) / 1.0e6);

            QByteArray restored;
            timer.restart();
            if (!manager.readBlob(ref, &restored, &error) || restored != payload) {
                std::cerr << "Scratch read/verification failed: " << error.toStdString() << '\n';
                return 1;
            }
            readMs.push_back(double(timer.nsecsElapsed()) / 1.0e6);
            if (!manager.removeBlob(ref, &error)) {
                std::cerr << "Scratch cleanup failed: " << error.toStdString() << '\n';
                return 1;
            }
        }
        const double mib = double(sizeMiB);
        std::cout << "payload_mib=" << sizeMiB
                  << " write_p50_ms=" << percentile(writeMs, 0.50)
                  << " write_p95_ms=" << percentile(writeMs, 0.95)
                  << " write_p50_mib_s=" << mib * 1000.0 / percentile(writeMs, 0.50)
                  << " read_verify_p50_ms=" << percentile(readMs, 0.50)
                  << " read_verify_p95_ms=" << percentile(readMs, 0.95)
                  << " read_verify_p50_mib_s=" << mib * 1000.0 / percentile(readMs, 0.50) << '\n';
    }
    return 0;
}
