#pragma once

#include <termios.h>

namespace groovebox::core {

class TerminalInput final {
public:
    TerminalInput() noexcept;
    ~TerminalInput();

    TerminalInput(const TerminalInput&) = delete;
    TerminalInput& operator=(const TerminalInput&) = delete;

    [[nodiscard]] bool isInteractive() const noexcept;
    bool readKey(char& key, int timeoutMilliseconds) noexcept;

private:
    termios originalSettings_{};
    bool configured_{false};
};

} // namespace groovebox::core
