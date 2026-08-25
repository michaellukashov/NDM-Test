#include <cerrno>
#include <climits>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#include "modem/config_loader.h"
#include "modem/session.h"

namespace {

constexpr int kDefaultBaud = 115200;
volatile sig_atomic_t g_stop_requested = 0;

void handle_signal(int) {
    g_stop_requested = 1;
}

void print_usage(FILE* stream, const char* prog) {
    std::fprintf(stream, "Usage: %s --device PATH --config PATH [--baud RATE]\n", prog);
    std::fprintf(stream, "\nOptions:\n");
    std::fprintf(stream, "  --device PATH   tty device to listen on (required)\n");
    std::fprintf(stream, "  --config PATH   expect=answer config file (required)\n");
    std::fprintf(stream, "  --baud RATE     baud rate (default %d)\n", kDefaultBaud);
    std::fprintf(stream, "  --help          show this help\n");
}

struct Options {
    std::string device;
    std::string config;
    int baud = kDefaultBaud;
};

bool baud_to_speed(int baud, speed_t& speed) {
    switch (baud) {
#ifdef B50
        case 50: speed = B50; return true;
#endif
#ifdef B75
        case 75: speed = B75; return true;
#endif
#ifdef B110
        case 110: speed = B110; return true;
#endif
#ifdef B134
        case 134: speed = B134; return true;
#endif
#ifdef B150
        case 150: speed = B150; return true;
#endif
#ifdef B200
        case 200: speed = B200; return true;
#endif
#ifdef B300
        case 300: speed = B300; return true;
#endif
#ifdef B600
        case 600: speed = B600; return true;
#endif
#ifdef B1200
        case 1200: speed = B1200; return true;
#endif
#ifdef B1800
        case 1800: speed = B1800; return true;
#endif
#ifdef B2400
        case 2400: speed = B2400; return true;
#endif
#ifdef B4800
        case 4800: speed = B4800; return true;
#endif
#ifdef B9600
        case 9600: speed = B9600; return true;
#endif
#ifdef B19200
        case 19200: speed = B19200; return true;
#endif
#ifdef B38400
        case 38400: speed = B38400; return true;
#endif
#ifdef B57600
        case 57600: speed = B57600; return true;
#endif
#ifdef B115200
        case 115200: speed = B115200; return true;
#endif
#ifdef B230400
        case 230400: speed = B230400; return true;
#endif
        default: return false;
    }
}

bool parse_args(int argc, char** argv, Options& out, bool& show_help) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help") {
            show_help = true;
            return true;
        }
        if (arg == "--device" || arg == "--config" || arg == "--baud") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "error: %s requires a value\n", arg.c_str());
                return false;
            }
            const std::string value = argv[++i];
            if (arg == "--device") {
                out.device = value;
            } else if (arg == "--config") {
                out.config = value;
            } else {
                errno = 0;
                char* end = nullptr;
                const long parsed = std::strtol(value.c_str(), &end, 10);
                speed_t ignored{};
                if (errno == ERANGE || end == value.c_str() || *end != '\0' ||
                    parsed <= 0 || parsed > INT_MAX ||
                    !baud_to_speed(static_cast<int>(parsed), ignored)) {
                    std::fprintf(stderr, "error: unsupported baud rate '%s'\n", value.c_str());
                    return false;
                }
                out.baud = static_cast<int>(parsed);
            }
            continue;
        }
        std::fprintf(stderr, "error: unknown argument '%s'\n", arg.c_str());
        return false;
    }

    if (!show_help && (out.device.empty() || out.config.empty())) {
        std::fprintf(stderr, "error: --device and --config are required\n");
        return false;
    }
    return true;
}

bool configure_tty(int fd, int baud, struct termios& original) {
    if (::tcgetattr(fd, &original) != 0) {
        return false;
    }

    speed_t speed{};
    if (!baud_to_speed(baud, speed)) {
        return false;
    }

    struct termios configured = original;
    ::cfmakeraw(&configured);
    configured.c_cflag &= ~static_cast<tcflag_t>(CSIZE | PARENB | CSTOPB | CRTSCTS);
    configured.c_cflag |= CS8 | CLOCAL | CREAD;
    configured.c_iflag &= ~(IXON | IXOFF | IXANY | ICRNL | INLCR | BRKINT | ISTRIP);
    configured.c_oflag &= ~OPOST;

    if (::cfsetispeed(&configured, speed) != 0 || ::cfsetospeed(&configured, speed) != 0) {
        return false;
    }
    return ::tcsetattr(fd, TCSANOW, &configured) == 0;
}

void restore_tty(int fd, const struct termios& original) {
    ::tcsetattr(fd, TCSANOW, &original);
}

struct SignalState {
    struct sigaction old_int{};
    struct sigaction old_term{};
    struct sigaction old_pipe{};
    bool installed = false;
};

bool install_signal_handlers(SignalState& state) {
    struct sigaction action{};
    action.sa_handler = handle_signal;
    ::sigemptyset(&action.sa_mask);

    if (::sigaction(SIGINT, &action, &state.old_int) != 0) {
        return false;
    }
    if (::sigaction(SIGTERM, &action, &state.old_term) != 0) {
        ::sigaction(SIGINT, &state.old_int, nullptr);
        return false;
    }

    struct sigaction ignore_pipe{};
    ignore_pipe.sa_handler = SIG_IGN;
    ::sigemptyset(&ignore_pipe.sa_mask);
    if (::sigaction(SIGPIPE, &ignore_pipe, &state.old_pipe) != 0) {
        ::sigaction(SIGTERM, &state.old_term, nullptr);
        ::sigaction(SIGINT, &state.old_int, nullptr);
        return false;
    }

    state.installed = true;
    return true;
}

void restore_signal_handlers(const SignalState& state) {
    if (!state.installed) {
        return;
    }
    ::sigaction(SIGPIPE, &state.old_pipe, nullptr);
    ::sigaction(SIGTERM, &state.old_term, nullptr);
    ::sigaction(SIGINT, &state.old_int, nullptr);
}

bool write_all(int fd, const std::string& data) {
    size_t offset = 0;
    while (offset < data.size()) {
        const ssize_t written = ::write(fd, data.data() + offset, data.size() - offset);
        if (written < 0) {
            if (errno == EINTR && !g_stop_requested) {
                continue;
            }
            return false;
        }
        if (written == 0) {
            return false;
        }
        offset += static_cast<size_t>(written);
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options opts;
    bool show_help = false;
    if (!parse_args(argc, argv, opts, show_help)) {
        print_usage(stderr, argv[0]);
        return 1;
    }
    if (show_help) {
        print_usage(stdout, argv[0]);
        return 0;
    }

    modem::ConfigResult config = modem::load_config(opts.config);
    if (!config.ok) {
        for (const std::string& error : config.errors) {
            std::fprintf(stderr, "config error: %s\n", error.c_str());
        }
        return 1;
    }

    const int fd = ::open(opts.device.c_str(), O_RDWR | O_NOCTTY);
    if (fd < 0) {
        std::perror("open device");
        return 1;
    }

    struct termios original{};
    if (!configure_tty(fd, opts.baud, original)) {
        std::fprintf(stderr, "error: failed to configure tty\n");
        ::close(fd);
        return 1;
    }

    SignalState signals;
    if (!install_signal_handlers(signals)) {
        restore_tty(fd, original);
        ::close(fd);
        std::fprintf(stderr, "error: failed to install signal handlers\n");
        return 1;
    }

    modem::Session session(std::move(config.rules));
    std::string buffer;
    buffer.reserve(modem::kMaxCommandBytes);
    bool overlong = false;
    bool suppress_lf = false;
    bool io_ok = true;

    auto flush_line = [&]() {
        if (buffer.empty() && !overlong) {
            return;
        }

        const bool echo_before = session.echo_enabled();
        modem::Response response;
        if (overlong) {
            response.is_error = true;
            response.body = "ERROR";
        } else {
            response = session.process(buffer);
        }

        std::string output;
        output.reserve(buffer.size() + response.body.size() + 4);
        if (echo_before && !overlong) {
            output += buffer;
            output += "\r\n";
        }
        output += response.body;
        output += "\r\n";
        if (!write_all(fd, output)) {
            io_ok = false;
            g_stop_requested = 1;
        }

        buffer.clear();
        overlong = false;
    };

    unsigned char byte = 0;
    while (!g_stop_requested) {
        const ssize_t read_count = ::read(fd, &byte, 1);
        if (read_count < 0) {
            if (errno == EINTR && !g_stop_requested) {
                continue;
            }
            if (!g_stop_requested) {
                std::perror("read device");
                io_ok = false;
            }
            break;
        }
        if (read_count == 0) {
            break;
        }

        if (byte == '\r') {
            flush_line();
            suppress_lf = true;
        } else if (byte == '\n') {
            if (!suppress_lf) {
                flush_line();
            }
            suppress_lf = false;
        } else {
            suppress_lf = false;
            if (!overlong) {
                if (buffer.size() < modem::kMaxCommandBytes) {
                    buffer.push_back(static_cast<char>(byte));
                } else {
                    overlong = true;
                }
            }
        }
    }

    restore_tty(fd, original);
    restore_signal_handlers(signals);
    ::close(fd);
    return io_ok ? 0 : 1;
}
