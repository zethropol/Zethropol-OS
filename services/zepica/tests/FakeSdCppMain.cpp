#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QStringList>
#include <QTextStream>
#include <QThread>

#include <atomic>
#include <csignal>

namespace {

std::atomic<bool> g_sigtermReceived{false};

void handleSigterm(int)
{
    g_sigtermReceived.store(true);
}

void printFullHelp(QTextStream &out, const QString &mode)
{
    out << "usage: sd-cli [arguments]\n"
        << "  -m, --model [MODEL]              path to full model\n"
        << "  --diffusion-model [PATH]         path to standalone diffusion model\n"
        << "  --vae [VAE]                      path to vae\n"
        << "  --clip_l [PATH]                  path to clip_l\n"
        << "  --t5xxl [PATH]                   path to t5xxl\n"
        << "  -p, --prompt [PROMPT]            the prompt to render\n"
        << "  -n, --negative-prompt [PROMPT]   the negative prompt\n"
        << "  -W, --width [N]                  image width\n"
        << "  -H, --height [N]                 image height\n"
        << "  --steps [N]                      number of sample steps\n"
        << "  --cfg-scale [SCALE]              unconditional guidance scale\n"
        << "  -s, --seed [SEED]                RNG seed\n"
        << "  --offload-to-cpu                 place weights in RAM\n"
        << "  --vae-tiling                     process vae in spatial tiles\n"
        << "  --backend [SPEC]                 runtime backend (e.g. cpu, vulkan0, cuda0, metal)\n"
        << "  --params-backend [SPEC]          model parameter placement backend\n"
        << "  --list-devices                   list available devices as name<TAB>description\n"
        << "  -o, --output [PATH]              path to write result image to\n";
    Q_UNUSED(mode);
}

} // namespace

// Controlled CLI test fixture modeled after upstream leejet/stable-diffusion.cpp documentation
// (`https://github.com/leejet/stable-diffusion.cpp` -> `examples/cli/README.md`, `docs/guides/backend.md`).
// NOTE (UNVERIFIED): Because no local stable-diffusion.cpp checkout/binary is installed in this offline
// environment, exact commit-SHA/release-tag equivalence is marked UNVERIFIED and NOT claimed as real binary proof.
int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments().mid(1);
    const QString mode = qEnvironmentVariable("FAKE_SDCPP_MODE", QStringLiteral("with_progress"));
    const int sleepMs = qEnvironmentVariableIntValue("FAKE_SDCPP_SLEEP_MS");
    const int ignoreSigtermMs = qEnvironmentVariableIntValue("FAKE_SDCPP_IGNORE_SIGTERM_MS");
    const QString holdFile = qEnvironmentVariable("FAKE_SDCPP_HOLD_FILE");
    const QString readyFile = qEnvironmentVariable("FAKE_SDCPP_READY_FILE");
    const QString argsLogPath = qEnvironmentVariable("FAKE_SDCPP_ARGS_LOG");

    if (ignoreSigtermMs > 0 || !holdFile.isEmpty()) {
        struct sigaction sa{};
        sa.sa_handler = handleSigterm;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;
        sigaction(SIGTERM, &sa, nullptr);
    }

    QTextStream out(stdout);

    if (args.contains(QStringLiteral("--version"))) {
        if (mode == QStringLiteral("version_unsupported")) {
            out << "error: unknown argument: --version\n";
            out.flush();
            return 1;
        }
        out << "stable-diffusion.cpp fixture-0.2\n";
        out.flush();
        return 0;
    }

    // TEST1: Explicit separation of `--help` and `-h` behaviors
    if (args.contains(QStringLiteral("--help"))) {
        if (mode == QStringLiteral("help_short_only") || mode == QStringLiteral("help_both_fail")) {
            out << "error: --help unsupported\n";
            out.flush();
            return 1;
        }
        if (mode == QStringLiteral("help_divergent_incomplete")) {
            // `--help` exits 0 but omits required `--steps` and `-o/--output`
            out << "usage: sd-cli\n  -m, --model [M]\n  -p, --prompt [P]\n  -W, --width [N]\n  -H, --height [N]\n";
            out.flush();
            return 0;
        }
        if (mode == QStringLiteral("corrupt_help")) {
            out << "sd 1.0.0\nUsage: sd [OPTIONS] <FIND> <REPLACE_WITH> [FILES]...\n";
            out.flush();
            return 0;
        }
        printFullHelp(out, mode);
        out.flush();
        return 0;
    }

    if (args.contains(QStringLiteral("-h"))) {
        if (mode == QStringLiteral("help_long_only") || mode == QStringLiteral("help_both_fail")) {
            out << "error: -h unsupported\n";
            out.flush();
            return 1;
        }
        if (mode == QStringLiteral("corrupt_help")) {
            out << "sd 1.0.0\n";
            out.flush();
            return 0;
        }
        printFullHelp(out, mode);
        out.flush();
        return 0;
    }

    if (args.contains(QStringLiteral("--list-devices"))) {
        if (mode == QStringLiteral("cpu_only")) {
            out << "cpu\tHost CPU\n";
        } else if (mode == QStringLiteral("multi_gpu")) {
            out << "vulkan0\tAMD Radeon RX 560D (0000:01:00.0, 4096 MB)\n"
                << "vulkan1\tAMD Radeon RX 7800 XT (0000:03:00.0, 16384 MB)\n"
                << "cpu\tHost CPU\n";
        } else if (mode == QStringLiteral("unknown_gpu")) {
            out << "vulkan0\tGeneric Unidentified GPU (16384 MB)\n"
                << "cpu\tHost CPU\n";
        } else {
            out << "vulkan0\tAMD Radeon RX 7800 XT (0000:03:00.0, 16384 MB)\n"
                << "cpu\tHost CPU\n";
        }
        out.flush();
        return 0;
    }

    if (!readyFile.isEmpty()) {
        QFile rf(readyFile);
        if (rf.open(QIODevice::WriteOnly)) {
            rf.write("ready");
            rf.close();
        }
    }

    if (!argsLogPath.isEmpty()) {
        QFile logFile(argsLogPath);
        if (logFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            logFile.write(args.join(QLatin1Char('\n')).toUtf8());
        }
    }

    // Deterministic gate: stay alive (even after SIGTERM) while `holdFile` exists on disk
    if (!holdFile.isEmpty()) {
        while (QFileInfo::exists(holdFile)) {
            QThread::msleep(10);
        }
        if (g_sigtermReceived.load()) {
            return 143;
        }
    }

    QString outPath;
    int reqWidth = 32;
    int reqHeight = 32;
    for (int i = 0; i + 1 < args.size(); ++i) {
        if (args.at(i) == QStringLiteral("-o") || args.at(i) == QStringLiteral("--output")) {
            outPath = args.at(i + 1);
        } else if (args.at(i) == QStringLiteral("-W") || args.at(i) == QStringLiteral("--width")) {
            const int w = args.at(i + 1).toInt();
            if (w > 0) reqWidth = w;
        } else if (args.at(i) == QStringLiteral("-H") || args.at(i) == QStringLiteral("--height")) {
            const int h = args.at(i + 1).toInt();
            if (h > 0) reqHeight = h;
        }
    }

    const int totalWait = std::max(0, sleepMs);
    const int slices = std::max(1, totalWait / 15);
    for (int i = 1; i <= slices; ++i) {
        if (g_sigtermReceived.load()) {
            QThread::msleep(static_cast<unsigned long>(ignoreSigtermMs));
            return 143;
        }
        if (totalWait > 0) {
            QThread::msleep(15);
        }
        if (mode == QStringLiteral("with_progress")) {
            out << "[INFO] loading shard 1/2\n";
            out << "\x1b[32m|====| " << i << "/" << slices << " - 12.5 it/s\x1b[0m\n";
            out.flush();
        }
    }

    if (g_sigtermReceived.load()) {
        QThread::msleep(static_cast<unsigned long>(ignoreSigtermMs));
        return 143;
    }

    if (mode == QStringLiteral("nonzero_exit")) {
        out << "error: Vulkan out of device memory\n";
        out.flush();
        return 2;
    }

    if (mode == QStringLiteral("missing_png")) {
        return 0;
    }

    if (mode == QStringLiteral("corrupt_png")) {
        QFile f(outPath);
        if (f.open(QIODevice::WriteOnly)) {
            f.write("\x89PNG\r\n\x1a\nNOT_A_VALID_IHDR");
        }
        return 0;
    }

    if (mode == QStringLiteral("gpu_reset_exit0")) {
        out << "[W] device memory precheck on Vulkan0: need 3570.47 MB device / 3058.47 MB budget, available 2478.64 MB device / unlimited budget. Continuing with the backend allocation\n";
        out << "amdgpu: The CS has cancelled because the context is lost. This context is guilty of a hard recovery.\n";
        out.flush();
        QImage img(reqWidth, reqHeight, QImage::Format_RGBA8888);
        img.fill(QColor(QStringLiteral("#2979FF")));
        img.save(outPath, "PNG");
        return 0;
    }

    if (mode == QStringLiteral("wrong_resolution")) {
        QImage img(64, 64, QImage::Format_RGBA8888);
        img.fill(QColor(QStringLiteral("#2979FF")));
        img.save(outPath, "PNG");
        return 0;
    }

    QImage img(reqWidth, reqHeight, QImage::Format_RGBA8888);
    img.fill(QColor(QStringLiteral("#2979FF")));
    img.save(outPath, "PNG");
    return 0;
}
