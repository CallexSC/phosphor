#pragma once
#include <atomic>
#include <stddef.h>

// Decoder task reports progress. Only the local file owner accepts EOF.
class LocalDecode {
    enum State : unsigned char { Waiting, Output, Terminal };
    std::atomic<State> state{Waiting};
public:
    void reset() { state = Waiting; }

    void error(int result) {
        // decodeError stops on -100. Other errors request sync/reset.
        if (result == -100) state = Terminal;
        else if (state != Terminal) state = Waiting;
    }

    void output(int result, int consumed, int samples) {
        if (state != Terminal && result == 0 && consumed > 0 && samples > 0) state = Output;
    }

    bool complete(bool eof, bool received, bool readError, size_t remaining, bool validTag) const {
        return state == Output && eof && received && !readError &&
               (validTag ? remaining == 128 : remaining == 0);
    }
};
