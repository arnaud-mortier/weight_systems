#include <iostream>
#include <sqlite3.h>
#include <vector>
#include <sstream>
#include <string>
#include <algorithm>
#include <Eigen/Sparse>

// Fonction pour transformer la permutation pour le cas "+"
std::vector<int> transformPermutationPlus(const std::vector<int>& permutation) {
    int n = permutation.size();
    //std::cout << "n = " << n << std::endl; //on a compris, n=10
    std::vector<int> K = permutation;
    //std::cout << "K = " << K[0] << K[1] << K[2] << K[3] << K[4] << K[5] << K[6] << K[7] << K[8] << K[9] << std::endl;
    if (n > 2 && K[1] < n) {
        int k1 = K[1];
        K.erase(K.begin() + n - 1);  // Suppression de K[n-1]
        K.erase(K.begin() + k1);     // Suppression de K[k1]
        K.erase(K.begin() + 1);      // Suppression de K[1]

        for (int& value : K) {
            if (value < k1 and value != 0) {
                value -= 1;
            } else { if (value != 0)
                value -= 2;
            }
        }
    }
    //Kstr = permutation_to_string(K);
    //std::cout << "Ktrans = " << K[0] << K[1] << K[2] << K[3] << K[4] << K[5] << K[6] << std::endl;
    return K;
}

//Fonction pour récupérer le nombre de CD à n-1 cordes
int getNumberOfCDs(const char* dbPath, int n) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    int CDnum = 0;

    if (sqlite3_open(dbPath, &db) != SQLITE_OK) {
        std::cerr << "Can't open database: " << sqlite3_errmsg(db) << std::endl;
        return -1;
    }

    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT MAX([id]) FROM " + tableName;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0) != SQLITE_OK) {
        std::cerr << "Failed to prepare 1st statement: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_close(db);
        return -1;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        CDnum = sqlite3_column_int(stmt, 0);
    } else {
        std::cerr << "Failed to get number of CDs: " << sqlite3_errmsg(db) << std::endl;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);

    return CDnum;
}

//Fonction pour récupérer le nombre de V-diags
int getNumberOfVs(const char* dbPath, int n) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    int Vnum = 0;

    if (sqlite3_open(dbPath, &db) != SQLITE_OK) {
        std::cerr << "Can't open database: " << sqlite3_errmsg(db) << std::endl;
        return -1;
    }

    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT MAX([id]) FROM " + tableName;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0) != SQLITE_OK) {
        std::cerr << "Failed to prepare 2nd statement: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_close(db);
        return -1;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        Vnum = sqlite3_column_int(stmt, 0);
    } else {
        std::cerr << "Failed to get number of Vs: " << sqlite3_errmsg(db) << std::endl;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);

    return Vnum;
}


// Fonction pour transformer la permutation pour le cas "-"
std::vector<int> transformPermutationMinus(const std::vector<int>& permutation) {
    int n = permutation.size();
    std::vector<int> K = permutation;
    //std::cout << "K = " << K[0] << K[1] << K[2] << K[3] << K[4] << K[5] << K[6] << K[7] << K[8] << K[9] << std::endl;
    
    if (n > 2 && K[n-1] + 1 < n) {
        int k1_plus_1 = K[K[n-1] + 1];
        int pos = K[n-1] + 1;
        K.erase(K.begin() + n - 1);  // Suppression de K[n-1]
        K.erase(K.begin() + n - 2);  // Suppression de K[n-2]
        if (pos < K.size()) {
            K.erase(K.begin() + pos);  // Suppression de K[K[n-1] + 1]
        }

        for (int& value : K) {
            if (value > pos) {
                value -= 1;
            } 
        }
    }
    //std::cout << "Ktrans = " << K[0] << K[1] << K[2] << K[3] << K[4] << K[5] << K[6] << std::endl;
    return K;
}



// Fonction pour convertir une permutation en une chaîne unique
std::string permutationToString(const std::vector<int>& perm) {
    std::ostringstream oss;
    for (int num : perm) {
        oss << num;
    }
    return oss.str();
}


// Fonction pour obtenir l'identifiant de la chaîne dans la base de données "CorrespCD.db"
int getIdFromCorrespGD(const std::string& str, int n) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    const char* dbName = "idCD.db";
    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT id FROM " + tableName + " WHERE code = ?";
    int id = -1;

    if (sqlite3_open(dbName, &db) == SQLITE_OK) {
        if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, str.c_str(), -1, SQLITE_TRANSIENT);
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                id = sqlite3_column_int(stmt, 0);
            }
            sqlite3_finalize(stmt);
        }
        sqlite3_close(db);
    }

    return id;
}

// Fonction pour insérer les résultats dans la nouvelle base de données
void insertResult(sqlite3* db, int col, int row, int value, int n) {
    sqlite3_stmt* stmt;
    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "INSERT INTO " + tableName + " (col, row, value) VALUES (?, ?, ?)";

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, col); //code V à intégrer
        sqlite3_bind_int(stmt, 2, row); //code GD intégré
        sqlite3_bind_int(stmt, 3, value);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

// Fonction principale pour vérifier les conditions et insérer les résultats
int checkConditionsAndInsert(const std::vector<int>& permutation, int id, Eigen::SparseMatrix<int>& M, int N) { // attention ici N est le nombre qu'on appelle n partout ailleurs.

    std::string pstr = permutationToString(permutation) ; 
    //std::cout << "on essaie de gérer " << pstr << "avec n = " << N << std::endl;
    
    int n = permutation.size();
    int lastElement = permutation[n-1];
    //std::cout << n << "  " << lastElement << std::endl;

    if (permutation[lastElement] == 1) {
        std::vector<int> transformedPermutation = transformPermutationPlus(permutation);
        if (transformedPermutation.size() == n - 3) {
            std::string transformedStr = permutationToString(transformedPermutation);
            //std::cout << "on cherche donc " << transformedStr << "dans les GD à nombre de cordes = " << N-1 << " pour mettre un " << 1 << std::endl;
            int newId = getIdFromCorrespGD(transformedStr, N-1);
            if (newId != -1) {
                M.coeffRef(newId, id)++;
                //std::cout << M.coeffRef(1, 2) << std::endl;
            }
        }
    }

    if (lastElement + 1 < n && permutation[lastElement + 1] == n - 2) {
        std::vector<int> transformedPermutation = transformPermutationMinus(permutation);
        if (transformedPermutation.size() == n - 3) {
            std::string transformedStr = permutationToString(transformedPermutation);
            //std::cout << "on cherche donc " << transformedStr << "dans les GD à nombre de cordes = " << N-1 << " pour mettre un " << -1 << std::endl;
            int newId = getIdFromCorrespGD(transformedStr, N-1);
            if (newId != -1) {
                M.coeffRef(newId, id)--;
                //std::cout << M.coeffRef(1, 2) << std::endl;
            }
            else {std::cerr << "Diagram not found. Did you forget to build idCD.db at level n-1?" << std::endl;
            return 1;
            }
        }
    }
return 0;    
}

std::vector<int> parsePermutation(const std::string& permutationStr) {
    std::vector<int> permutation;
    std::stringstream ss(permutationStr);
    int number;

    while (ss >> number) {
        permutation.push_back(number);
    }

    return permutation;
}

int main() {
    int n;
    std::cout << "Please enter the desired number of chords (degree of the cocycles) : n = " << std::flush;
    std::cin >> n;
        //First safeguard: check that all the required diagram tables are present, namely here CD.db, V.db and idV.db with n-chords. We will only check idV.db since it cannot exist without the other two.
    
{   //First checking that the (n-1)-chord table does exist in idCD.db
    const char* checkdb = "idCD.db";
    std::string tableName = std::to_string(n-1) + " chords";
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

    if (!tableExists) {
        std::cerr << "Error: the list of " << n-1 << "-chord idCD-diagrams hasn't been built in "
                  << checkdb << "; please run idCD_gen ; aborting." << std::endl;
        return 1;
    }
   //std::cout << "[DEBUG] Table does not exist, continuing." << std::endl;
}
    
{   //Second: checking that the n-chord table does exist in idV.db
    const char* checkdb = "idV.db";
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

    if (!tableExists) {
        std::cerr << "Error: the list of " << n << "-chord idV-diagrams hasn't been built in "
                  << checkdb << "; please run idV_gen ; aborting." << std::endl;
        return 1;
    }
   //std::cout << "[DEBUG] Table does not exist, continuing." << std::endl;
}
    
            {//Third: checking that the n-chord table doesn't already exist in GEM.db
    const char* checkdb = "GEM.db";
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
    
    
    
    sqlite3* db;
    sqlite3* resultDb;
    sqlite3_stmt* stmt;
    const char* VdbName = "V.db";
    const char* CDdbName = "CD.db";
    int col = getNumberOfVs(VdbName, n) + 1;
    int row = getNumberOfCDs(CDdbName, n-1) + 1;
    Eigen::SparseMatrix<int> M(row, col);
    M.reserve(2*col);


    const char* resultDbName = "GEM.db";
    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT [id], [code] FROM " + tableName;

    if (sqlite3_open(VdbName, &db) != SQLITE_OK) {
        std::cerr << "Cannot open database: " << sqlite3_errmsg(db) << std::endl;
        return 1;
    }

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare third statement: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_close(db);
        return 1;
    }

    if (sqlite3_open(resultDbName, &resultDb) != SQLITE_OK) {
        std::cerr << "Cannot open IntRotMat database: " << sqlite3_errmsg(resultDb) << std::endl;
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return 1;
    }

    sql = "CREATE TABLE IF NOT EXISTS " + tableName + " (col INTEGER, row INTEGER, value INTEGER)";
    sqlite3_exec(resultDb, sql.c_str(), nullptr, nullptr, nullptr);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int id = sqlite3_column_int(stmt, 0);
        const unsigned char* permutationText = sqlite3_column_text(stmt, 1);
        std::string permutationStr(reinterpret_cast<const char*>(permutationText));
        std::vector<int> permutation = parsePermutation(permutationStr);

        int ccai = checkConditionsAndInsert(permutation, id, M, n);
        if (ccai == 1) {
        std::cerr << "Aborting." << std::endl;
        return 1;
        }
    }
    
    for (int k = 0; k < M.outerSize(); ++k) {
        for (Eigen::SparseMatrix<int>::InnerIterator it(M, k); it; ++it) {
        //std::cout << "On s'apprete à rentrer : (" << it.row() << ", " << it.col() << ", " << it.col() << ", " << it.value() << ")"<< std::endl;
            int newId = it.row();
            int id = it.col();
            int value = it.value();
            //std::cout << M.coeffRef(newId, id) << std::endl;
            insertResult(resultDb, id, newId, value, n);
        }
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    sqlite3_close(resultDb);

std::cout << "Evaluation Matrix successfully stored in GEM.db" << std::endl;

    return 0;
}

