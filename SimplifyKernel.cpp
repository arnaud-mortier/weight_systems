#include <iostream>
#include <vector>
#include <chrono>
#include <sqlite3.h>
#include <cmath>
#include <numeric>
#include <algorithm>
#include <map>

using namespace std;
using namespace std::chrono;

struct Vector {
    int id;
    vector<int> coordinates;
};

int getComplexity(const vector<int>& v) {
    int complexity = 0;
    for (int value : v) {
        complexity += abs(value);
    }
    return complexity;
}

int computeGcd(const vector<int>& v) {
int g = 0; for (int x : v) g = std::gcd(g, x); return g ? g : 1;
}

void readVectorsFromDatabase(vector<Vector>& vectors, int n) {
    sqlite3* db;
    if (sqlite3_open("solutions.db", &db) != SQLITE_OK) {
        cerr << "Error while opening the first database." << endl;
        return;
    }

    string tableName = "[" + to_string(n) + " chords]";
    string sql = "SELECT [col], [row], [value] FROM " + tableName;
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0) != SQLITE_OK) {
        cerr << "Error while preparing the first SQL request." << endl;
        sqlite3_close(db);
        return;
    }

    map<int, vector<int>> tempVectors;
    int max_row = 0;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int col = sqlite3_column_int(stmt, 0);
        int row = sqlite3_column_int(stmt, 1);
        int value = sqlite3_column_int(stmt, 2);
        if (value != 0) {
            tempVectors[col].resize(max(static_cast<int>(tempVectors[col].size()), row + 1));
            tempVectors[col][row] = value;
            if (row > max_row) {
                max_row = row;
            }
        }
    }

    for (const auto& pair : tempVectors) {
        vectors.push_back(Vector{pair.first, pair.second});
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

void simplifyVectors(vector<Vector>& vectors) {
    auto start = high_resolution_clock::now();
    bool anySimplifiedGlobal = true;
    map<pair<int, int>, bool> B;
    for (int i = 0 ; i < vectors.size() ; ++i) {
        for (int j = 0 ; j < vectors.size() ; ++j) {
            B[{i,j}]=0;
        }
    }

    while (anySimplifiedGlobal) {
        anySimplifiedGlobal = false;

        for (int i = vectors.size() - 1; i >= 0; --i) {
            vector<int>& v0 = vectors[i].coordinates;
            int bestComplexityInit = getComplexity(v0);
            int bestComplexity = bestComplexityInit;
            vector<int> bestSimplification = v0;
            bool foundBetter = false;

            for (int j = 0; j < vectors.size(); ++j) {
                if (j != i && B[{i,j}]==0) {
                    vector<int>& v = vectors[j].coordinates;
                    size_t max_size = max(v0.size(), v.size());
                    vector<int> v_add(max_size, 0), v_sub(max_size, 0);

                    for (size_t k = 0; k < max_size; ++k) {
                        int v0_val = (k < v0.size()) ? v0[k] : 0;
                        int v_val = (k < v.size()) ? v[k] : 0;

                        v_add[k] = v0_val + v_val;
                        v_sub[k] = v0_val - v_val;
                    }

                    int compv_add = getComplexity(v_add);
                    int compv_sub = getComplexity(v_sub);
                    
                    if (compv_add >= getComplexity(v0) && compv_sub >= getComplexity(v0)) { //si v ne peut pas aider v0
                       B[{i,j}]=1;
                    }

                    if (compv_add < bestComplexity) {
                        bestComplexity = compv_add;
                        bestSimplification = v_add;
                        foundBetter = true;
                    } else if (compv_sub < bestComplexity) {
                        bestComplexity = compv_sub;
                        bestSimplification = v_sub;
                        foundBetter = true;
                    }
                }
            }

            if (foundBetter) {
                int g = computeGcd(bestSimplification);
                if (g > 1) {
                    for (int& x : bestSimplification) x /= g;
                    cout << "Divided vector " << i << " by gcd " << g
                         << ", complexity " << bestComplexity << " -> "
                         << bestComplexity / g << endl;
                    bestComplexity /= g;
                }
                cout << "Simplifying " << i << " from complexity " << bestComplexityInit
                     << " to complexity " << bestComplexity << endl;
                v0 = bestSimplification;
                anySimplifiedGlobal = true;
                for (int j = 0 ; j < vectors.size() ; ++j) {
                    B[{i,j}]=0; B[{j,i}]=0;
                }
            }
        }

        auto now = high_resolution_clock::now();
        if (duration_cast<minutes>(now - start).count() >= 300) {
            break;
        }
    }
}

void saveVectorsToDatabase(const vector<Vector>& vectors, int n) {
    sqlite3* db;
    if (sqlite3_open("SSOLS.db", &db) != SQLITE_OK) {
        cerr << "Error while opening the second database." << endl;
        return;
    }

    string tableName = "[" + to_string(n) + " chords]";
    string sql = "CREATE TABLE IF NOT EXISTS " + tableName + " (col INTEGER, row INTEGER, value REAL)";
    sqlite3_exec(db, sql.c_str(), 0, 0, 0);

    sql = "INSERT INTO " + tableName + " (col, row, value) VALUES (?, ?, ?)";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0) != SQLITE_OK) {
        cerr << "Error while preparing the second SQL request." << endl;
        sqlite3_close(db);
        return;
    }

    for (const Vector& vec : vectors) {
        for (size_t i = 0; i < vec.coordinates.size(); ++i) {
            double value = vec.coordinates[i];
            if (value != 0.0) {
                sqlite3_bind_int(stmt, 1, vec.id);
                sqlite3_bind_int(stmt, 2, i);
                sqlite3_bind_double(stmt, 3, value);
                sqlite3_step(stmt);
                sqlite3_reset(stmt);
            }
        }
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

int main() {
    int n;
    cout << "Please enter the number of chords (degree of the cocycles): n = " << flush;
    cin >> n;
    
    {//The main body part here is simply checking that the n-chord table doesn't already exist in SSOLS.db
    const char* checkdb = "SSOLS.db";
    std::string tableName = std::to_string(n) + " chords";
    sqlite3* db = nullptr;
   //std::cout << "[DEBUG] Opening database: " << checkdb << std::endl;
    if (sqlite3_open(checkdb, &db) != SQLITE_OK) {
        std::cerr << "Cannot open database " << checkdb << ": "
                  << (db ? sqlite3_errmsg(db) : "unknown error") << std::endl;
        sqlite3_close(db);
        return 1;
    }

    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT name FROM sqlite_master WHERE type='table';";

    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
   //std::cout << "[DEBUG] prepare rc = " << rc << std::endl;
    if (rc != SQLITE_OK) {
        std::cerr << "Prepare failed: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_close(db);
        return 1;
    }

   //std::cout << "[DEBUG] Tables visible in the database:" << std::endl;
    bool tableExists = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char* name = sqlite3_column_text(stmt, 0);
       //std::cout << "[DEBUG]   - "
       //           << (name ? reinterpret_cast<const char*>(name) : "(null)")
       //           << std::endl;
        if (name && tableName == reinterpret_cast<const char*>(name)) {
            tableExists = true;
        }
    }
    sqlite3_finalize(stmt);

   //std::cout << "[DEBUG] tableName = '" << tableName << "'"
   //           << ", tableExists = " << (tableExists ? "true" : "false")
   //           << std::endl;
    sqlite3_close(db);

    if (tableExists) {
        std::cerr << "Error: table '" << tableName << "' already exists in "
                  << checkdb << "; aborting." << std::endl;
        return 1;
    }
   //std::cout << "[DEBUG] Table does not exist, continuing." << std::endl;
}
    
    vector<Vector> vectors;

    readVectorsFromDatabase(vectors, n);
    simplifyVectors(vectors);
    saveVectorsToDatabase(vectors, n);

    return 0;
}

