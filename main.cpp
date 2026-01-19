#include <iostream>
#include "db_structs.h"
#include "parser.h"

using namespace std;

map<string, Table> database;

string read_command() {
    string command;
    char ch;
    while (cin.get(ch)) {
        command += ch;
        if (ch == ';') {
            break;
        }
    }
    return command;
}

int main() {
    cout << "Database Shell (Variant 1). Type commands ending with ';'" << endl;

    while (true) {
        cout << "> ";
        string command_text = read_command();

        if (command_text.empty()) continue;
        if (command_text == "exit;" || command_text == "EXIT;") break;

        for (char &c : command_text) {
            if (c == '\n' || c == '\r') c = ' ';
        }

        process_command(command_text);
    }

    return 0;
}