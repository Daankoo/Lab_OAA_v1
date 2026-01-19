#pragma once
#include <vector>
#include <string>
#include <map>

using namespace std;

using Row = vector<string>;

struct Table {
    string name;
    vector<string> column_names;
    vector<Row> rows;
};

extern map<string, Table> database;
