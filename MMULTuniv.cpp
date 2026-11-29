#include <iostream>
#include <string>
#include <fstream>
#include <limits>
#include <vector>
#include <unordered_map>
#include <sqlite3.h>

struct MatrixEntry {
    int row;
    int col;
    double value;
};

class Matrix {
public:
    Matrix(const std::string& dbPath, const std::string& tableName)
        : dbPath(dbPath), tableName(tableName) {
        loadMatrix();
    }

    const std::vector<MatrixEntry>& getEntries() const {
        return entries;
    }

private:
    std::string dbPath;
    std::string tableName;
    std::vector<MatrixEntry> entries;

    void loadMatrix() {
        sqlite3* db;
        if (sqlite3_open(dbPath.c_str(), &db) != SQLITE_OK) {
            std::cerr << "Cannot open database: " << sqlite3_errmsg(db) << std::endl;
            return;
        }

        std::string sql = "SELECT row, col, value FROM " + tableName;
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
            std::cerr << "Failed to prepare statement: " << sqlite3_errmsg(db) << std::endl;
            sqlite3_close(db);
            return;
        }

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            int row = sqlite3_column_int(stmt, 0);
            int col = sqlite3_column_int(stmt, 1);
            double value = sqlite3_column_double(stmt, 2);
            entries.push_back({row, col, value});
        }

        sqlite3_finalize(stmt);
        sqlite3_close(db);

        // Debug: Print loaded matrix
        std::cout << "Loaded matrix from " << tableName << " (" << dbPath << "):" << std::endl;
        //for (const auto& entry : entries) {
        //    std::cout << "  (" << entry.row << ", " << entry.col << ", " << entry.value << ")" << std::endl;
        //}
    }
};

// Fonction pour vérifier si un fichier existe
bool fileExists(const std::string& filename) {
    std::ifstream file(filename);
    return file.good();
}

std::vector<MatrixEntry> multiplyMatrices(const std::vector<MatrixEntry>& A, const std::vector<MatrixEntry>& B) {
    std::unordered_map<int, std::unordered_map<int, double>> result;

    for (const auto& a : A) {
        for (const auto& b : B) {
            if (a.col == b.row) {
                result[a.row][b.col] += a.value * b.value;
                //std::cout << "Multiplying A(" << a.row << "," << a.col << ") with B(" << b.row << "," << b.col << "): " << a.value << " * " << b.value << " = " << a.value * b.value << std::endl;
            }
        }
    }

    std::vector<MatrixEntry> resultEntries;
    for (const auto& row : result) {
        for (const auto& col : row.second) {
            if (col.second != 0) {
                resultEntries.push_back({row.first, col.first, col.second});
            }
        }
    }

    // Debug: Print result entries
    //std::cout << "Resulting entries:" << std::endl;
    //for (const auto& entry : resultEntries) {
    //    std::cout << "  (" << entry.row << ", " << entry.col << ", " << entry.value << ")" << std::endl;
    //}

    return resultEntries;
}

void saveMatrix(const std::vector<MatrixEntry>& entries, const std::string& dbPath, const std::string& tableName) {
    sqlite3* db;
    if (sqlite3_open(dbPath.c_str(), &db) != SQLITE_OK) {
        std::cerr << "Cannot open database: " << sqlite3_errmsg(db) << std::endl;
        return;
    }

    std::string sql = "CREATE TABLE IF NOT EXISTS " + tableName + " (row INT, col INT, value REAL)";
    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to create table: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_close(db);
        return;
    }

    sql = "INSERT INTO " + tableName + " (row, col, value) VALUES (?, ?, ?)";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare insert statement: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_close(db);
        return;
    }

    for (const auto& entry : entries) {
      if (entry.value != 0.0) {
        //std::cout << "Inserting entry: (" << entry.row << ", " << entry.col << ", " << entry.value << ")" << std::endl;
        sqlite3_bind_int(stmt, 1, entry.row);
        sqlite3_bind_int(stmt, 2, entry.col);
        sqlite3_bind_double(stmt, 3, entry.value);
        if (sqlite3_step(stmt) != SQLITE_DONE) {
            std::cerr << "Failed to insert entry: " << sqlite3_errmsg(db) << std::endl;
        }
        sqlite3_reset(stmt);
      }
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

int main() {
    int n;
    std::cout << "Please enter the desired number of chords (degree of the cocycles) : n = " << std::flush;
    std::cin >> n;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');  // Ignore the remaining input
    
        std::string dbPathA;
    std::cout << "Please enter the name of the database that contains the left matrix (without the extension .db, and no spaces allowed) : " << std::flush;
    std::cin >> dbPathA;
    dbPathA += ".db";

    if (!fileExists(dbPathA)) {
        std::cerr << "Error: the file " << dbPathA << " doesn't exist." << std::endl;
        return 1;
    }

    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');  // Ignore the remaining input

    std::string dbPathB;
    std::cout << "Please enter the name of the database that contains the right matrix (without the extension .db, and no spaces allowed) : " << std::flush;
    std::cin >> dbPathB;
    dbPathB += ".db";

    if (!fileExists(dbPathB)) {
        std::cerr << "Error: the file " << dbPathB << " doesn't exist." << std::endl;
        return 1;
    }

    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');  // Ignore the remaining input
    
    std::string dbPathC;
    std::cout << "Please enter the name of the database where to store the product matrix (without the extension .db, and no spaces allowed) : " << std::flush;
    std::cin >> dbPathC;
    dbPathC = dbPathC + ".db";
    
    std::string tableName = "[" + std::to_string(n) + " chords]";

    Matrix matrixA(dbPathA, tableName);
    Matrix matrixB(dbPathB, tableName);

    auto entriesA = matrixA.getEntries();
    auto entriesB = matrixB.getEntries();

    if (entriesA.empty() || entriesB.empty()) {
        std::cerr << "One of the matrices is empty, check your database or table names." << std::endl;
        return 1;
    }

    auto resultEntries = multiplyMatrices(entriesA, entriesB);

    saveMatrix(resultEntries, dbPathC, tableName);

    std::cout << "Matrix multiplication result stored in " << dbPathC << std::endl;
    return 0;
}

