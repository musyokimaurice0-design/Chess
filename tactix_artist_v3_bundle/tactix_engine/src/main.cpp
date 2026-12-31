#include "uci.h"
#include "bitboard.h"
#include "zobrist.h"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    tactix::bitboards::init();
    tactix::zobrist::init();

    tactix::UCI uci;

    if (argc > 1) {
        std::string cmd;
        for (int i = 1; i < argc; ++i) {
            if (i > 1) cmd += " ";
            cmd += argv[i];
        }
        std::string out;
        uci.execute_command(cmd, out);
        std::cout << out << std::flush;
        return 0;
    }

    uci.loop();
    return 0;
}
