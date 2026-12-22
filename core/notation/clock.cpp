// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/clock.h"

#include <algorithm>
#include <charconv>
#include <string_view>

namespace core {

namespace {

constexpr std::string_view kCommand = "[%clk";
constexpr std::string_view kBlank = " \t\r\n";

std::string_view trimmed(std::string_view text)
{
    const std::size_t start = text.find_first_not_of(kBlank);
    if (start == std::string_view::npos)
        return {};
    return text.substr(start, text.find_last_not_of(kBlank) - start + 1);
}

// The digit limit prevents overflows.
std::optional<int> readNumber(std::string_view text, std::size_t maxDigits)
{
    int value = 0;
    const char *end = text.data() + text.size();
    if (text.empty() || text.size() > maxDigits || text.front() == '-')
        return std::nullopt;
    const auto [stop, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc() || stop != end)
        return std::nullopt;
    return value;
}

// h:mm:ss, on Chess.com also with tenths
std::optional<std::chrono::milliseconds> readTime(std::string_view text)
{
    const std::size_t first = text.find(':');
    const std::size_t second = first == std::string_view::npos ? first : text.find(':', first + 1);
    if (second == std::string_view::npos)
        return std::nullopt;
    const std::size_t dot = std::min(text.find('.', second), text.size());

    const std::optional<int> hours = readNumber(text.substr(0, first), 6);
    const std::optional<int> minutes = readNumber(text.substr(first + 1, second - first - 1), 2);
    const std::optional<int> seconds = readNumber(text.substr(second + 1, dot - second - 1), 2);
    std::string fraction = dot < text.size() ? std::string(text.substr(dot + 1)) : "0";
    if (fraction.size() < 3)
        fraction.append(3 - fraction.size(), '0');
    const std::optional<int> milliseconds = readNumber(fraction, 3);
    if (!hours || !minutes || !seconds || !milliseconds || *minutes > 59 || *seconds > 59)
        return std::nullopt;
    return std::chrono::hours(*hours) + std::chrono::minutes(*minutes) + std::chrono::seconds(*seconds)
        + std::chrono::milliseconds(*milliseconds);
}

} // namespace

std::optional<std::chrono::milliseconds> takeClock(std::string &comment)
{
    const std::string_view text = comment;
    const std::size_t start = text.find(kCommand);
    if (start == std::string_view::npos)
        return std::nullopt;
    const std::size_t end = text.find(']', start);
    if (end == std::string_view::npos)
        return std::nullopt;
    const std::size_t valueStart = start + kCommand.size();
    const auto time = readTime(trimmed(text.substr(valueStart, end - valueStart)));
    if (!time)
        return std::nullopt;

    const std::string_view before = trimmed(text.substr(0, start));
    const std::string_view after = trimmed(text.substr(end + 1));
    std::string rest(before);
    if (!before.empty() && !after.empty())
        rest += ' ';
    rest += after;
    comment = std::move(rest);
    return time;
}

std::string writeClock(std::chrono::milliseconds time)
{
    const auto twoDigits = [](long long value) { return (value < 10 ? "0" : "") + std::to_string(value); };
    const long long total = time.count();
    const long long seconds = total / 1000;
    std::string text = "[%clk " + std::to_string(seconds / 3600) + ':' + twoDigits(seconds / 60 % 60) + ':'
        + twoDigits(seconds % 60);
    if (const long long fraction = total % 1000; fraction != 0) {
        const std::string digits = std::to_string(1000 + fraction).substr(1);
        text += '.' + digits.substr(0, digits.find_last_not_of('0') + 1);
    }
    return text + ']';
}

} // namespace core
