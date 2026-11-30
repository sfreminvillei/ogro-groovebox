#include "groovebox/core/TerminalInput.hpp"

#include <cerrno>

#include <poll.h>
#include <unistd.h>

namespace groovebox::core {

TerminalInput::TerminalInput() noexcept
{
    if (isatty(STDIN_FILENO) == 0
        || tcgetattr(STDIN_FILENO, &originalSettings_) != 0) {
        return;
    }

    termios raw = originalSettings_;
    raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    configured_ = tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0;
}

TerminalInput::~TerminalInput()
{
    if (configured_) {
        static_cast<void>(tcsetattr(STDIN_FILENO, TCSANOW, &originalSettings_));
    }
}

bool TerminalInput::isInteractive() const noexcept
{
    return configured_;
}

bool TerminalInput::readKey(char& key, const int timeoutMilliseconds) noexcept
{
    pollfd descriptor{};
    descriptor.fd = STDIN_FILENO;
    descriptor.events = POLLIN;

    int result = 0;
    do {
        result = poll(&descriptor, 1, timeoutMilliseconds);
    } while (result < 0 && errno == EINTR);

    if (result <= 0 || (descriptor.revents & POLLIN) == 0) {
        return false;
    }
    return read(STDIN_FILENO, &key, 1) == 1;
}

} // namespace groovebox::core
