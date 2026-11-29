#include "done_table.hpp"

#include <cstdio>
#include <cstdlib>

#include <chrono>
#include <iostream>
#include <sqlite3.h>
#include <vector>
#include <tuple>
#include <map>
#include <cmath>
#include <numeric>
#include <algorithm>
#include <thread>
#include <utility>
#include <climits>

using namespace std;

void checkSQLiteError(int rc, sqlite3* db, const char* msg) {
    if (rc != SQLITE_OK && rc != SQLITE_DONE && rc != SQLITE_ROW) {
        cerr << "SQLite error: " << msg << ": " << sqlite3_errmsg(db) << endl;
        if (db) {
            sqlite3_close(db);
        }
        exit(rc);
    }
}

int computeGcd(const vector<int>& v) {
int g = 0; for (int x : v) g = std::gcd(g, x); return g ? g : 1;
}

map<pair<int, int>, int> loadSparseMatrixFromDatabase(const char* dbName, int& rows, int& cols, int n) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT [row], [col], [value] FROM " + tableName;
    int rc = sqlite3_open(dbName, &db);
    checkSQLiteError(rc, db, "Failed to open database");

    rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0);
    checkSQLiteError(rc, db, "Failed to prepare 1st statement");

    map<pair<int, int>, int> matrix;
    rows = 0;
    cols = 0;

    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        int row = sqlite3_column_int(stmt, 0);
        int col = sqlite3_column_int(stmt, 1);
        int value = sqlite3_column_int(stmt, 2);
        if (value != 0) {
            matrix[{row, col}] = value;
        }
        if (row > rows) rows = row;
        if (col > cols) cols = col;
    }

    checkSQLiteError(rc, db, "Failed to step through rows");

    sqlite3_finalize(stmt);
    sqlite3_close(db);

    rows++;
    cols++;

    return matrix;
}

// Fonction pour calculer le PGCD
int gcd(int a, int b) {
    while (b != 0) {
        int t = b;
        b = a % b;
        a = t;
    }
    return abs(a);
}


// Fonction pour enregistrer la matrice dans une base de données SQLite
void saveIntMatrixToDatabase(const map<pair<int, int>, int>& matrix, int rows, int cols, const char* dbName, int n) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    int rc = sqlite3_open(dbName, &db);
    if (rc) {
        cerr << "Can't open database: " << sqlite3_errmsg(db) << endl;
        return;
    }

    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "CREATE TABLE IF NOT EXISTS " + tableName + " (row INTEGER, col INTEGER, value INTEGER)";
    rc = sqlite3_exec(db, sql.c_str(), 0, 0, 0);
    if (rc != SQLITE_OK) {
        cerr << "SQL error: " << sqlite3_errmsg(db) << endl;
        sqlite3_close(db);
        return;
    }

    sql = "INSERT INTO " + tableName + " (row, col, value) VALUES (?, ?, ?)";
    rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0);
    if (rc != SQLITE_OK) {
        cerr << "Failed to prepare 2nd statement: " << sqlite3_errmsg(db) << endl;
        sqlite3_close(db);
        return;
    }

    for (const auto& element : matrix) {
        if (element.second != 0) {
            sqlite3_bind_int(stmt, 1, element.first.first);
            sqlite3_bind_int(stmt, 2, element.first.second);
            sqlite3_bind_int(stmt, 3, element.second);

            rc = sqlite3_step(stmt);
            if (rc != SQLITE_DONE) {
                cerr << "Execution failed: " << sqlite3_errmsg(db) << endl;
            }
            sqlite3_reset(stmt);
        }
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

// Fonction pour enregistrer la matrice de flottants dans une base de données SQLite
void saveDoubleMatrixToDatabase(const map<pair<int, int>, double>& matrix, int rows, int cols, const char* dbName, int n) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    int rc = sqlite3_open(dbName, &db);
    if (rc) {
        cerr << "Can't open database: " << sqlite3_errmsg(db) << endl;
        return;
    }

    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "CREATE TABLE IF NOT EXISTS " + tableName + " (row INTEGER, col INTEGER, value REAL)";
    rc = sqlite3_exec(db, sql.c_str(), 0, 0, 0);
    if (rc != SQLITE_OK) {
        cerr << "SQL error: " << sqlite3_errmsg(db) << endl;
        sqlite3_close(db);
        return;
    }

    sql = "INSERT INTO " + tableName + " (row, col, value) VALUES (?, ?, ?)";
    rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0);
    if (rc != SQLITE_OK) {
        cerr << "Failed to prepare 3rd statement: " << sqlite3_errmsg(db) << endl;
        sqlite3_close(db);
        return;
    }

    for (const auto& element : matrix) {
        if (element.second != 0) {
            sqlite3_bind_int(stmt, 1, element.first.first);
            sqlite3_bind_int(stmt, 2, element.first.second);
            sqlite3_bind_double(stmt, 3, element.second);

            rc = sqlite3_step(stmt);
            if (rc != SQLITE_DONE) {
                cerr << "Execution failed: " << sqlite3_errmsg(db) << endl;
            }
            sqlite3_reset(stmt);
        }
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
}


// Fonction pour compter le nombre d'éléments non nuls dans une ligne
int countNonZeroElements(const map<pair<int, int>, int>& matrix, int row, int cols) {
    int count = 0;
    for (int j = 0; j < cols; ++j) {
        auto it = matrix.find({row, j});
        if (it != matrix.end() && it->second != 0) {
            count++;
        }
    }
    return count;
}

// Type definition for better readability
typedef map<pair<int, int>, int> IntMatrix;
typedef map<pair<int, int>, double> DoubleMatrix;


// Function to convert the matrix to reduced row echelon form
void toReducedRowEchelonForm(IntMatrix& matrix, int rows, int cols) {
    
    for (int row = rows - 1; row >= 0; --row) {
      //std::cout << "RREF at pivot number " << row << std::endl;
        int pivot_col = -1;
        // Find the pivot in the current row
        for (int col = 0; col < cols; ++col) {
            auto it = matrix.find({row, col});
            if (it != matrix.end()) {
                if (matrix[{row, col}] != 0) {
                    pivot_col = col;
                    break;
                }
            }
        }

        // If there is no pivot in this row, continue to the next row
        if (pivot_col == -1) continue;

        int pivot_value = matrix[{row, pivot_col}];
        
        
        // Make the pivot positive
        if (pivot_value < 0) {
            for (int col = pivot_col; col < cols; ++col) {
                auto it = matrix.find({row, col});
                if (it != matrix.end()) {
                    matrix[{row, col}] *= -1;
                }
            }
        pivot_value *= -1; //update !!
        }
        
        // Make the pivot equal to 1 in case it is the gcd of its own row
        //int rowgcd = 
        //for (int col = pivot_col ; col < cols ; ++col) {
        
        //}
        
        pivot_value = matrix[{row, pivot_col}];
            
        if (abs(pivot_value)==1) {
            // Eliminate all entries above the pivot
            for (int upper_row = 0; upper_row < row; ++upper_row) {
                auto it = matrix.find({upper_row, pivot_col});
                if (it != matrix.end()) {
                    int factor = matrix[{upper_row, pivot_col}];
                    for (int col = pivot_col; col < cols; ++col) {
                        auto jt = matrix.find({row, col});
                        if (jt != matrix.end()) {
                            matrix[{upper_row, col}] -= factor * matrix[{row, col}];
                        }
                    }
                }
            }
        } else { // gérer les abs(pivots) différents de 1
        // multiplier chaque ligne au-dessus du pivot ayant une entrée active non nulle par lcm(entrée active de la ligne ; pivot) / entrée active de la ligne, c'est-à-dire par pivot/gcd (de sorte que l'entrée active elle-même se retrouve égale au lcm)
        // puis soustraire de la ligne le produit de la ligne pivot par lcm/pivot, c'est-à-dire entrée/gcd, de sorte que l'entrée active se retrouve à 0. 
            for (int upper_row = 0; upper_row < row; ++upper_row) { //pour chaque ligne (upper_row) au-dessus du pivot
                auto it = matrix.find({upper_row, pivot_col}); //regarder si l'entrée active est non nulle
                if (it != matrix.end() && it->second !=0) {// on a trouvé une ligne au-dessus du pivot avec une entrée active non nulle
                    int factor = it->second;
                    for (int col = 0; col < cols; ++col) { 
                        auto kt = matrix.find({upper_row, col});
                        if (kt != matrix.end() && kt->second !=0) {
                            matrix[{upper_row, col}] *= pivot_value/gcd(pivot_value,factor); //on multiplie toute la ligne par lcm(pivot,entrée active)/entrée active
                        }
                    }
                    factor *= pivot_value/gcd(pivot_value,factor); //notre entrée active s'est fait multiplier comme les autres. Attention à l'ordre des opérations.
                    
                    for (int col = pivot_col; col < cols; ++col) { 
                        auto jt = matrix.find({row, col});
                        if (jt != matrix.end() && jt->second !=0) {
                            matrix[{upper_row, col}] -= (jt->second)*factor/gcd(pivot_value,factor);
                        }
                    }
                }
            }
        }
    }
}


void gaussJordanElimination(map<pair<int, int>, int>& matrix, int rows, int cols, int n, vector<pair<int, int>>& swappedColumns) {
    int lead = 0;
    int deferredCount = 0;
    auto startTime = chrono::steady_clock::now();

    for (int r = 0; r < rows; ++r) {
        //cout << "GJ at row number " << r << " with lead = " << lead << endl;
        if (lead >= cols) break;

        auto currentTime = chrono::steady_clock::now();
        auto elapsedTime = chrono::duration_cast<chrono::minutes>(currentTime - startTime).count();
        if (elapsedTime >= 10) {
            cout << "Do you wish to stop? (yes/no): ";
            string response;
            cin >> response;
            if (response == "yes") {
                //saveIntMatrixToDatabase(matrix, rows, cols, "intermediate_matrix.db", n);
                //cout << "État actuel de la matrice non enregistré dans 'intermediate_matrix.db'. Arrêt du programme." << endl;
                return;
            }
            startTime = chrono::steady_clock::now();
        }

        bool foundCandidates = false;
        vector<pair<int, int>> candidates;
        while (!foundCandidates) {
            for (int i = r; i < rows; ++i) {
                auto it = matrix.find({i, lead});
                if (it != matrix.end() && it->second != 0) {
                    candidates.push_back({i, it->second});
                }
            }

            if (candidates.empty()) {
                lead++;
                if (lead >= cols) {                
                  if (swappedColumns.empty()) {
                    cout << "No columns were swapped." << endl;
                    } else {
                    cout << "The following columns were swapped: " << endl;
                    for (const auto& [col1, col2] : swappedColumns) {
                        cout << col1 << " <-> " << col2 << endl;
                    }
                  }
                    return;
                }
            } else {
                foundCandidates = true;
            }
        }

        vector<pair<int, int>> ones;
        copy_if(candidates.begin(), candidates.end(), back_inserter(ones), [](const pair<int, int>& p) {
            return p.second == 1 || p.second == -1;
        });

        pair<int, int> pivot;
        if (!ones.empty()) {
            pivot = *min_element(ones.begin(), ones.end(), [&matrix, cols](const pair<int, int>& p1, const pair<int, int>& p2) {
                return countNonZeroElements(matrix, p1.first, cols) < countNonZeroElements(matrix, p2.first, cols);
            });
        } else {
            cout << "looking for a gcd..." << endl;
            vector<int> columnValues;
            for (const auto& candidate : candidates) {
                columnValues.push_back(candidate.second);
            }
                int colGCD = columnValues[0];
                for (size_t j = 1; j < columnValues.size(); ++j) {
                    colGCD = gcd(colGCD, columnValues[j]);
                }
                cout << "equal to " << colGCD << endl;
                vector<pair<int, int>> gcdCandidates;
                copy_if(candidates.begin(), candidates.end(), back_inserter(gcdCandidates), [colGCD](const pair<int, int>& p) {
                    return p.second == colGCD || p.second == -colGCD;
                });

                pair<int, int> gcdCandidate;
                bool foundGcdLine = false;
                for (const auto& candidate : gcdCandidates) {
                    int row = candidate.first;
                    int rowGCD = abs(candidate.second);
                    for (int j = 0; j < cols; ++j) {
                        if (j != lead) {
                            auto it = matrix.find({row, j});
                            if (it != matrix.end()) {
                                rowGCD = gcd(rowGCD, abs(it->second));
                            }
                        }
                    }
                    if (rowGCD == colGCD) {
                        gcdCandidate = candidate;
                        foundGcdLine = true;
                        cout << "found (+ row condition) !" << endl;
                        break;
                    }
                }

                if (foundGcdLine) {
                    int row = gcdCandidate.first;
                    int gcdValue = gcdCandidate.second;
                    for (int j = 0; j < cols; ++j) {
                        auto it = matrix.find({row, j});
                        if (it != matrix.end()) {
                            matrix[{row, j}] /= gcdValue;
                        }
                    }
                    pivot = {row, 1};
                } else {
                    if (!gcdCandidates.empty()) {
                        cout << "found (no row condition)" << endl;
                        pivot = *min_element(gcdCandidates.begin(), gcdCandidates.end(), [&matrix, cols](const pair<int, int>& p1, const pair<int, int>& p2) {
                            return countNonZeroElements(matrix, p1.first, cols) < countNonZeroElements(matrix, p2.first, cols);
                        });
                    } else {
                        if (deferredCount < cols - lead - 1) {
                            for (int i = 0; i < rows; ++i) {
                                auto it = matrix.find({i,lead}); auto jt = matrix.find({i, cols - 1 - deferredCount});
                                if (it != matrix.end() || jt != matrix.end()) {
                                    swap(matrix[{i, lead}], matrix[{i, cols - 1 - deferredCount}]);
                                }
                            }
                            cout << "swap " << lead << " and " << cols - 1 - deferredCount << endl;
                            swappedColumns.push_back({lead, cols - 1 - deferredCount});
                            deferredCount++;
                            lead--;
                            r--;  // Ajout de cette ligne pour décrémenter le compteur de ligne active
                        } else {
                            while (true) {
                                int minDiff = INT_MAX;
                                int rowA = -1, rowB = -1;
                                for (size_t i = 0; i < candidates.size(); ++i) {
                                    for (size_t j = i + 1; j < candidates.size(); ++j) {
                                        int diff = abs(abs(candidates[i].second) - abs(candidates[j].second));
                                        if (diff < minDiff && diff!=0) {
                                            minDiff = diff;
                                            rowA = candidates[i].first;
                                            rowB = candidates[j].first;
                                        }
                                    }
                                }
                                if (minDiff == INT_MAX || rowA == -1 || rowB == -1) break;
                                if (matrix[{rowA, lead}]*matrix[{rowB, lead}]>0) {
                                    for (int j = 0; j < cols; ++j) {    
                                        auto jt = matrix.find({rowB, j});
                                        if (jt != matrix.end()) {
                                            matrix[{rowA, j}] -=  matrix[{rowB, j}];
                                        }
                                    }
                                } else {
                                    for (int j = 0; j < cols; ++j) {
                                    auto jt = matrix.find({rowB, j});
                                        if (jt != matrix.end()) {
                                    matrix[{rowA, j}] += matrix[{rowB, j}];
                                        }
                                    }
                                }

                                if (abs(matrix[{rowA, lead}]) == colGCD) {
                                    pivot = {rowA, colGCD};
                                    break;
                                }
                                candidates.clear();
                                for (int i = r; i < rows; ++i) {
                                    if (matrix.find({i, lead}) != matrix.end()) {
                                        if (matrix[{i, lead}] != 0) {
                                        candidates.push_back({i, matrix[{i, lead}]});
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
        }

        if (pivot.second != 0) {
            int i = pivot.first;
            if (i != r) {
                for (int j = 0; j < cols; ++j) {
                    auto it = matrix.find({i, j});auto rt = matrix.find({r, j});
                                        if (it != matrix.end() || rt != matrix.end()) {
                    swap(matrix[{i, j}], matrix[{r, j}]);
                    }
                }
            }

            for (int i = r + 1; i < rows; ++i) {
                auto it = matrix.find({i, lead});
                if (it != matrix.end()) {
                    int lv = matrix[{i, lead}];
                    if (lv != 0) {
                        for (int j = lead; j < cols; ++j) {
                            auto jt = matrix.find({r, j});
                            if (jt != matrix.end() && jt->second != 0) {
                                matrix[{i, j}] -= lv * matrix[{r, j}] / matrix[{r, lead}];
                            }
                        }
                    }
                }
            }
        }
        ++lead;
    }

    if (swappedColumns.empty()) {
                    cout << "No columns were swapped." << endl;
                    } else {
                    cout << "The following columns were swapped: " << endl;
                    for (const auto& [col1, col2] : swappedColumns) {
                        cout << col1 << " <-> " << col2 << endl;
                    }
                  }
}



vector<map<int, int>> findHomogeneousSolutions(const map<pair<int, int>, int>& rref, int rows, int cols) {
    vector<map<int, int>> solutions;
    vector<int> pivot(cols, -1);
    vector<int> tovip(rows, -1);
    int cpt = 0;
    //std::cout << rows << " " << cols << endl;
    //Reste à gérer les pivots différents de 1.

    for (int i = 0; i < rows; ++i) {
        for (int j = 0; j < cols; ++j) {
            //std::cout << i << " " << j << endl;
            auto it = rref.find({i, j});
            if (it != rref.end() && it->second != 0) {
                pivot[j] = i; tovip[i]=j;
                break;
            }
        }
    }
int CPT = 0;
    for (int j = 0; j < cols; ++j) {
        if (pivot[j] == -1) {++CPT; //À chaque colonne qui ne contient pas de pivot va être associée une solution.
            map<int, int> solution;
            
            int LC = 1; // Lead Coefficient, celui qu'on va mettre en position j de notre vecteur solution ; doit être le lcm des pivots situés sur des lignes qui ont un terme non nul en colonne j.
            for (int row = 0; row < rows; ++row) {
                auto it = rref.find({row, j});
                if (it != rref.end() && it->second != 0) {
                    LC *= rref.at({row,tovip[row]})/gcd(LC,rref.at({row,tovip[row]}));
                }
            }
            //std::cout << "solution " << CPT << " ; lcm " << LC << std::endl;
            solution[j] = LC;
            int gcdj = LC;
            
            for (int k = 0; k < cols; ++k) {
                if (pivot[k] != -1) {
                    auto it = rref.find({pivot[k], j});
                    if (it != rref.end() && it->second != 0) {
                    solution[k] = -rref.at({pivot[k], j})*LC/rref.at({pivot[k], k});
                    gcdj = std::gcd(gcdj,solution[k]);
                    }
                }
            }
            if (gcdj != 1) {
                for (auto& [cle, valeur] : solution) {
                    valeur /= gcdj;
                }
            }
            
            solutions.push_back(solution);
            cpt ++;
            //std::cout << "saving solution number " << cpt << std::endl;
        }
    }

    return solutions;
}

void saveSolutionsToDatabase(const char* dbName, vector<map<int, int>>& solutions, int n, const vector<pair<int, int>>& swappedColumns) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    std::string newTableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "CREATE TABLE IF NOT EXISTS " + newTableName + " ("
                                   "col INTEGER, " 
                                   "row INTEGER, " 
                                   "value INTEGER)";
    int rc = sqlite3_open(dbName, &db);
    checkSQLiteError(rc, db, "Failed to open database");

    rc = sqlite3_exec(db, sql.c_str(), 0, 0, 0);
    checkSQLiteError(rc, db, "Failed to create table");

    sql = "INSERT INTO " + newTableName + " (col, row, value) VALUES (?, ?, ?)";
    rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0);
    checkSQLiteError(rc, db, "Failed to prepare insert statement");

    for (int i = swappedColumns.size() - 1; i >= 0; --i) {
        int a = swappedColumns[i].first;
        int b = swappedColumns[i].second;
        std::cout << " unswapping columns " << a << " and " << b << std::endl;
        for (auto& solution : solutions) {
            if (solution.find(a) != solution.end() || solution.find(b) != solution.end()) {
                int temp = solution[a];
                solution[a] = solution[b];
                solution[b] = temp;
            }
        }
    }

    for (int i = 0; i < solutions.size(); ++i) {
        for (const auto& [index, value] : solutions[i]) {
            if (value != 0) {
                rc = sqlite3_bind_int(stmt, 1, i);
                checkSQLiteError(rc, db, "Failed to bind col (id_vector)");

                rc = sqlite3_bind_int(stmt, 2, index);
                checkSQLiteError(rc, db, "Failed to bind row (coord_index)");

                rc = sqlite3_bind_int(stmt, 3, value);
                checkSQLiteError(rc, db, "Failed to bind value");

                rc = sqlite3_step(stmt);
                checkSQLiteError(rc, db, "Failed to execute step");

                rc = sqlite3_reset(stmt);
                checkSQLiteError(rc, db, "Failed to reset statement");
            }
        }
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
}



int main() {
    int n;
    std::cout << "Please enter the desired number of chords (degree of the cocycles) : n = " << std::flush;
    std::cin >> n;

     // Safeguard: check that the n-chord table of Matrix.db is complete 
    
{    sqlite3* db_matrice = nullptr;
    if (sqlite3_open("Matrix.db", &db_matrice) != SQLITE_OK) {
        std::fprintf(stderr, "error: cannot open database: %s\n", sqlite3_errmsg(db_matrice));
        return EXIT_FAILURE;
    }

    const char* relations = "1T";
    if (!done_table::contains(db_matrice, n, relations)) {
        std::cout << "The Matrix.db is incomplete: 1T-relations with " << n <<"-chord diagrams are missing. Do you want to proceed and compute the kernel anyway? (y/n) : ";
        std::string ans;
        std::cin >> ans;
        if (ans != "y") {
        std::cout << "Aborting."<< std::endl;
        sqlite3_close(db_matrice);
        return EXIT_FAILURE;
        }
    }
    
    relations = "2T";
    if (!done_table::contains(db_matrice, n, relations)) {
        std::cout << "The Matrix.db is incomplete: 2T-relations with " << n <<"-chord diagrams are missing. Do you want to proceed and compute the kernel anyway? (y/n) : ";
        std::string ans;
        std::cin >> ans;
        if (ans != "y") {
        std::cout << "Aborting."<< std::endl;
        sqlite3_close(db_matrice);
        return EXIT_FAILURE;
        }
    }
    
        relations = "16-28T";
    if (!done_table::contains(db_matrice, n, relations)) {
        std::cout << "The Matrix.db is incomplete: 16-28T-relations with " << n <<"-chord diagrams are missing. Do you want to proceed and compute the kernel anyway? (y/n) : ";
        std::string ans;
        std::cin >> ans;
        if (ans != "y") {
        std::cout << "Aborting."<< std::endl;
        sqlite3_close(db_matrice);
        return EXIT_FAILURE;
        }
    }

    
    if (n>3) {
    const char* relations = "4x4T";
    if (!done_table::contains(db_matrice, n, relations)) {
        std::cout << "The Matrix.db is incomplete: 4x4T-relations with " << n <<"-chord diagrams are missing. Do you want to proceed and compute the kernel anyway? (y/n) : ";
        std::string ans;
        std::cin >> ans;
        if (ans != "y") {
        std::cout << "Aborting."<< std::endl;
        sqlite3_close(db_matrice);
        return EXIT_FAILURE;
        }
    }

    }
 }   
    



    auto start = std::chrono::high_resolution_clock::now();

    
    const char* inputDbName = "Matrix.db";
    const char* outputDbName = "solutions.db";
    // const char* outputBrutDbName = "solutionsNP.db";
    


{
    std::string tableName = std::to_string(n) + " chords";
    sqlite3* db = nullptr;
//    std::cout << "[DEBUG] Opening database: " << outputDbName << std::endl;
    if (sqlite3_open(outputDbName, &db) != SQLITE_OK) {
        std::cerr << "Cannot open database " << outputDbName << ": "
                  << (db ? sqlite3_errmsg(db) : "unknown error") << std::endl;
        sqlite3_close(db);
        return 1;
    }

    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT name FROM sqlite_master WHERE type='table';";

    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
  //  std::cout << "[DEBUG] prepare rc = " << rc << std::endl;
    if (rc != SQLITE_OK) {
        std::cerr << "Prepare failed: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_close(db);
        return 1;
    }

    //std::cout << "[DEBUG] Tables visible in the database:" << std::endl;
    bool tableExists = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char* name = sqlite3_column_text(stmt, 0);
      //  std::cout << "[DEBUG]   - "
        //          << (name ? reinterpret_cast<const char*>(name) : "(null)")
          //        << std::endl;
        if (name && tableName == reinterpret_cast<const char*>(name)) {
            tableExists = true;
        }
    }
    sqlite3_finalize(stmt);

//    std::cout << "[DEBUG] tableName = '" << tableName << "'"
  //            << ", tableExists = " << (tableExists ? "true" : "false")
    //          << std::endl;
    sqlite3_close(db);

    if (tableExists) {
        std::cerr << "Error: table '" << tableName << "' already exists in "
                  << outputDbName << "; aborting." << std::endl;
        return 1;
    }
    //std::cout << "[DEBUG] Table does not exist, continuing." << std::endl;
}

    int rows, cols;
    auto matrix = loadSparseMatrixFromDatabase(inputDbName, rows, cols, n);

    cout << "Matrix loaded from database:" << endl;
    for (const auto& [key, value] : matrix) {
        //cout << "row: " << key.first << ", col: " << key.second << ", value: " << value << endl;
    }
    //std::cout << rows << " lignes et " << cols << " colonnes." << std::endl;
    vector<pair<int, int>> swappedColumns;
    gaussJordanElimination(matrix, rows, cols, n, swappedColumns);
    
    //saveIntMatrixToDatabase(matrix, rows, cols, "GJ.db", n);
    
    cout << "After GJ step 1:" << endl;
    //for (const auto& [key, value] : matrix) {
        //cout << "row: " << key.first << ", col: " << key.second << ", value: " << value << endl;
    //}
    
    toReducedRowEchelonForm(matrix, rows, cols);
    cout << "After GJ step 2:" << endl;
    //for (const auto& [key, value] : RREFmatrix) {
        //cout << "row: " << key.first << ", col: " << key.second << ", value: " << value << endl;
    //}
    
    //saveIntMatrixToDatabase(matrix, rows, cols, "RREF.db", n);

    auto solutions = findHomogeneousSolutions(matrix, rows, cols);
    
    //vector<pair<int, int>> empt = {};
    //saveSolutionsToDatabase(outputBrutDbName, solutions, n, empt);

    saveSolutionsToDatabase(outputDbName, solutions, n, swappedColumns);
    
    

    //cout << "Homogeneous solutions have been saved to " << outputDbName << endl;
    
    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end - start;
    std::cout << "Execution time: " << elapsed.count() << " seconds." << std::endl;

    return 0;
}

