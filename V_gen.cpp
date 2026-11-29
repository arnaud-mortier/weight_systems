#include <iostream>
#include <vector>
#include <sqlite3.h>
#include <sstream>

// Fonction pour convertir un vecteur d'entiers en une chaîne de caractères
std::string convertir_en_chaine(const std::vector<int>& vec) {
    std::ostringstream oss;
    for (size_t i = 0; i < vec.size(); ++i) {
        if (i != 0) oss << " ";
        oss << vec[i];
    }
    return oss.str();
}

// error vector for sanity check
const std::vector<std::vector<int>>& errorVector() {
    static const std::vector<std::vector<int>> v{
        std::vector<int>{ 404 }    
    };
    return v;
}

// Fonction pour créer une nouvelle table dans la base de données
void creer_table(sqlite3* db, int n) {
    // Créer la nouvelle table "n cordes" si elle n'existe pas déjà
    std::string newTableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "CREATE TABLE IF NOT EXISTS " + newTableName + " ([id] INTEGER PRIMARY KEY AUTOINCREMENT, [code] TEXT)";
    char* err_msg = nullptr;

    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &err_msg) != SQLITE_OK) {
        std::cerr << "Error while creating the table: " << err_msg << std::endl;
        sqlite3_free(err_msg);
    }
}

// Fonction pour insérer une permutation dans la nouvelle table
void inserer_permutation(sqlite3* db, const std::vector<int>& permutation, int n) {
    std::string newTableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "INSERT INTO " + newTableName + " (code) VALUES (?)";
    sqlite3_stmt* stmt;

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Error while preparing insert: " << sqlite3_errmsg(db) << std::endl;
        return;
    }

    std::string permutation_str = convertir_en_chaine(permutation);

    if (sqlite3_bind_text(stmt, 1, permutation_str.c_str(), -1, SQLITE_STATIC) != SQLITE_OK) {
        std::cerr << "Error while binding text: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return;
    }

    if (sqlite3_step(stmt) != SQLITE_DONE) {
        std::cerr << "Insert error: " << sqlite3_errmsg(db) << std::endl;
    }

    sqlite3_finalize(stmt);
}

// Fonction pour lire les permutations depuis la base de données
std::vector<std::vector<int>> lire_permutations(sqlite3* db, int n) {
    std::vector<std::vector<int>> permutations;
    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT [code] FROM " + tableName;

    sqlite3_stmt* stmt;

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Error while preparing the instruction: " << sqlite3_errmsg(db) << std::endl;
        return errorVector();
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char* text = sqlite3_column_text(stmt, 0);
        std::stringstream ss(reinterpret_cast<const char*>(text));
        std::vector<int> code;
        int num;
        while (ss >> num) {
            code.push_back(num);
        }
        permutations.push_back(code);
    }

    sqlite3_finalize(stmt);
    return permutations;
}

// Fonction pour générer la nouvelle liste de permutations
std::vector<std::vector<int>> generateNewPermutations(const std::vector<std::vector<int>>& permutations) {
    std::vector<std::vector<int>> newPermutations;

    for (const auto& perm : permutations) {
        for (size_t i = 1; i < perm.size() - 1; ++i) {
            if (perm[i] < perm[i + 1]) {
                std::vector<int> newPerm = perm;
                newPerm.push_back(static_cast<int>(i));
                newPermutations.push_back(newPerm);
            }
        }
    }

    return newPermutations;
}

// Fonction pour imprimer les permutations
// void printPermutations(const std::vector<std::vector<int>>& permutations) {
//     for (const auto& perm : permutations) {
//         for (int num : perm) {
//             std::cout << num << " ";
//         }
//         std::cout << std::endl;
//     }
// }

int main() {
    int n;
    std::cout << "Please enter the desired number of chords (degree of the cocycles) : n = ";
    std::cin >> n;
    
        {//First checking that the n-chord table doesn't already exist in V.db
    const char* checkdb = "V.db";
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
    sqlite3* new_db;
    int rc = sqlite3_open("CD.db", &db);

    if (rc) {
        std::cerr << "Error while opening the database of chord diagrams (CD.db): " << sqlite3_errmsg(db) << std::endl;
        return rc;
    }

    std::vector<std::vector<int>> permutations = lire_permutations(db, n);
    
    if (permutations==errorVector()) {
    std::cerr << "Please check that CD.db contains the " << n << "-chord table. Aborting." << std::endl;
    return 1;}
    
    std::vector<std::vector<int>> newPermutations = generateNewPermutations(permutations);

   // std::cout << "New Permutations:" << std::endl;
   // printPermutations(newPermutations);

    sqlite3_close(db);

    if (sqlite3_open("V.db", &new_db)) {
        std::cerr << "Error while opening the database of V diagrams (V.db): " << sqlite3_errmsg(new_db) << std::endl;
        return 1;
    }

    creer_table(new_db, n);

    for (const auto& perm : newPermutations) {
        inserer_permutation(new_db, perm, n);
    }

    sqlite3_close(new_db);

    std::cout << "Success!" << std::endl;

    return 0;
}

