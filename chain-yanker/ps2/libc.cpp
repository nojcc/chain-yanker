#include "ps2/libc.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include "ps2host/memory.h"

namespace {

// Where the text goes, which can be longer than the room for it.
struct Output {
    char* to;
    size_t size;
    size_t length;

    void Add(const char* text, size_t count) {
        if (length < size) {
            std::memcpy(to + length, text, std::min(count, size - length));
        }
        length += count;
    }

    // Writes one value the way that format says, which is a single conversion.
    template <typename T> void Convert(const std::string& format, T value) {
        const int count = std::snprintf(nullptr, 0, format.c_str(), value);
        if (count > 0) {
            std::string text(static_cast<size_t>(count) + 1, '\0');
            std::snprintf(text.data(), text.size(), format.c_str(), value);
            Add(text.data(), static_cast<size_t>(count));
        }
    }
};

} // namespace

int Ps2_Format(char* to, size_t size, const char* format, va_list arguments) {
    Output output = {to, size, 0};
    while (*format != '\0') {
        if (*format != '%') {
            const size_t count = std::strcspn(format, "%");
            output.Add(format, count);
            format += count;
            continue;
        }
        std::string conversion(1, *format++);
        for (; *format != '\0' && std::strchr("-+ #.0123456789*", *format); format++) {
            if (*format == '*') {
                conversion += std::to_string(va_arg(arguments, int));
            } else {
                conversion += *format;
            }
        }
        bool isLong = false;
        for (; *format == 'l' || *format == 'h'; format++) {
            isLong = isLong || *format == 'l';
            conversion += *format == 'h' ? "h" : "";
        }
        const char letter = *format;
        if (letter == '\0') {
            break;
        }
        format++;
        if (letter == 's') {
            const char* text = static_cast<const char*>(Ps2Host::PointerTo(va_arg(arguments, unsigned int)));
            output.Convert(conversion + "s", text ? text : "(null)");
        } else if (std::strchr("eEfgG", letter)) {
            output.Convert(conversion + letter, va_arg(arguments, double));
        } else if (isLong && std::strchr("diouxX", letter)) {
            output.Convert(conversion + "ll" + letter, va_arg(arguments, long long));
        } else if (std::strchr("cdiouxX", letter)) {
            output.Convert(conversion + letter, va_arg(arguments, int));
        } else if (letter == 'p') {
            output.Convert("0x%x", va_arg(arguments, unsigned int));
        } else {
            output.Add(&letter, 1); // %%, or something that isn't a conversion
        }
    }
    if (size > 0) {
        to[std::min(output.length, size - 1)] = '\0';
    }
    return static_cast<int>(output.length);
}
