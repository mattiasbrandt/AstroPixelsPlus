#ifndef SERIAL_LINE_READER_H
#define SERIAL_LINE_READER_H

#include <stdint.h>

// Splits a serial byte stream into CR/LF-terminated lines. A line that is too long
// or contains a NUL is rejected whole, up to its terminator: resuming in the middle
// of it could run its tail as a command.
template <uint16_t kBufferSize>
class SerialLineReader
{
public:
    // Returns true when line() holds a complete, non-empty line. It stays valid
    // until the next push().
    bool push(char c)
    {
        if (c == '\r' || c == '\n')
        {
            bool ready = !fRejecting && fLength > 0;
            if (fRejecting)
                fRejectedCount++;
            fLine[fLength] = '\0';
            fLength = 0;
            fRejecting = false;
            return ready;
        }
        if (c == '\0' || fLength == kBufferSize - 1)
            fRejecting = true;
        if (!fRejecting)
            fLine[fLength++] = c;
        return false;
    }

    const char *line() const { return fLine; }
    uint32_t rejectedCount() const { return fRejectedCount; }

private:
    char fLine[kBufferSize] = "";
    uint16_t fLength = 0;
    bool fRejecting = false;
    uint32_t fRejectedCount = 0;
};

#endif
