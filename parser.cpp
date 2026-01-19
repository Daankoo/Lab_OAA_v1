#include "parser.h"
#include "db_structs.h"
#include <regex>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <iomanip>

using namespace std;

struct SortRule {
    int col_index;
    bool is_desc;
};

string trim(const string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (string::npos == first) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

string strip_quotes(const string& str) {
    string s = trim(str);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        return s.substr(1, s.size() - 2);
    }
    return s;
}

void print_table(const vector<string>& headers, const vector<Row>& rows) {
    if (headers.empty()) return;

    vector<size_t> widths(headers.size());
    for (size_t i = 0; i < headers.size(); ++i) {
        widths[i] = headers[i].length();
    }

    for (const auto& row : rows) {
        for (size_t i = 0; i < row.size(); ++i) {
            if (i < widths.size()) {
                widths[i] = max(widths[i], row[i].length());
            }
        }
    }

    auto print_line = [&]() {
        cout << "+";
        for (size_t w : widths) {
            cout << string(w + 2, '-') << "+";
        }
        cout << endl;
    };

    print_line();
    cout << "|";
    for (size_t i = 0; i < headers.size(); ++i) {
        cout << " " << left << setw(widths[i]) << headers[i] << " |";
    }
    cout << endl;
    print_line();

    for (const auto& row : rows) {
        cout << "|";
        for (size_t i = 0; i < row.size(); ++i) {
            cout << " " << left << setw(widths[i]) << row[i] << " |";
        }
        cout << endl;
    }
    print_line();
}

void handle_create(const smatch& matches) {
    string table_name = matches[1];
    string columns_content = matches[2];

    if (database.find(table_name) != database.end()) {
        cout << "Error: Table '" << table_name << "' already exists." << endl;
        return;
    }

    Table new_table;
    new_table.name = table_name;

    stringstream ss(columns_content);
    string segment;
    while (getline(ss, segment, ',')) {
        string col_name = trim(segment);
        if (!col_name.empty()) {
            new_table.column_names.push_back(col_name);
        }
    }

    database[table_name] = new_table;
    cout << "Table " << table_name << " has been created" << endl;
}

void handle_insert(const smatch& matches) {
    string table_name = matches[1];
    string values_content = matches[2];

    auto it = database.find(table_name);
    if (it == database.end()) {
        cout << "Error: Table '" << table_name << "' not found." << endl;
        return;
    }

    Table& table = it->second;
    Row new_row;

    stringstream ss(values_content);
    string segment;
    
    while (getline(ss, segment, ',')) {
        new_row.push_back(strip_quotes(segment));
    }

    if (new_row.size() != table.column_names.size()) {
        cout << "Error: Column count mismatch. Expected " << table.column_names.size() 
             << ", got " << new_row.size() << "." << endl;
        return;
    }

    table.rows.push_back(new_row);
    cout << "1 row has been inserted into " << table_name << "." << endl;
}

void handle_select(const smatch& matches) {
    string table_name = matches[1];
    string where_clause = matches[2];
    string order_by_clause = matches[3];

    if (database.find(table_name) == database.end()) {
        cout << "Error: Table '" << table_name << "' not found." << endl;
        return;
    }
    Table& table = database[table_name];
    vector<Row> result_rows = table.rows;

    if (!where_clause.empty()) {
        regex condition_pattern(R"(\s*([a-zA-Z0-9_]+)\s*>\s*(.+)\s*)");
        smatch cond_match;
        
        if (regex_match(where_clause, cond_match, condition_pattern)) {
            string col_left_name = cond_match[1];
            string val_right_clean = strip_quotes(cond_match[2]);

            int left_idx = -1;
            for (int i = 0; i < table.column_names.size(); ++i) {
                if (table.column_names[i] == col_left_name) {
                    left_idx = i;
                    break;
                }
            }

            if (left_idx == -1) {
                cout << "Error: Column '" << col_left_name << "' not found." << endl;
                return;
            }

            vector<Row> filtered;
            for (const auto& row : result_rows) {
                if (row[left_idx] > val_right_clean) {
                    filtered.push_back(row);
                }
            }
            result_rows = filtered;
        } else {
            cout << "Error: Invalid WHERE syntax. Only '>' is supported." << endl;
            return;
        }
    }

    if (!order_by_clause.empty()) {
        vector<SortRule> rules;
        stringstream ss(order_by_clause);
        string segment;

        while (getline(ss, segment, ',')) {
            stringstream ss2(segment);
            string col_name, direction;
            ss2 >> col_name;
            if (!(ss2 >> direction)) direction = "ASC";

            int col_idx = -1;
            for (int i = 0; i < table.column_names.size(); ++i) {
                if (table.column_names[i] == col_name) {
                    col_idx = i;
                    break;
                }
            }

            if (col_idx != -1) {
                rules.push_back({col_idx, trim(direction) == "DESC"});
            }
        }

        sort(result_rows.begin(), result_rows.end(), [&](const Row& a, const Row& b) {
            for (const auto& rule : rules) {
                if (a[rule.col_index] != b[rule.col_index]) {
                    if (rule.is_desc) return a[rule.col_index] > b[rule.col_index];
                    else return a[rule.col_index] < b[rule.col_index];
                }
            }
            return false;
        });
    }

    print_table(table.column_names, result_rows);
}

void process_command(const string& command) {
    smatch matches;

    static regex create_pattern(R"(\s*CREATE\s+([a-zA-Z][a-zA-Z0-9_]*)\s*\((.+)\);)", regex_constants::icase);
    static regex insert_pattern(R"(\s*INSERT\s+(?:INTO\s+)?([a-zA-Z][a-zA-Z0-9_]*)\s*\((.+)\);)", regex_constants::icase);
    static regex select_pattern(
        R"(\s*SELECT\s+FROM\s+([a-zA-Z0-9_]+)(?:\s+WHERE\s+(.+?))?(?:\s+ORDER_BY\s+(.+))?;)", 
        regex_constants::icase
    );

    if (regex_match(command, matches, create_pattern)) {
        handle_create(matches);
    }
    else if (regex_match(command, matches, insert_pattern)) {
        handle_insert(matches);
    }
    else if (regex_match(command, matches, select_pattern)) {
        handle_select(matches);
    }
    else {
        cout << "Error: Unknown command or syntax error." << endl;
    }
}