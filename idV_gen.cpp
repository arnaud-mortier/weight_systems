#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <sqlite3.h>
#include <chrono>

// Fonction pour convertir une permutation en une chaîne unique
std::string permutation_to_string(const std::vector<int>& perm) {
    std::ostringstream oss;
    for (int num : perm) {
        oss << num;
    }
    return oss.str();
}

// Fonction pour créer la table des correspondances dans la base de données
void creer_table_correspondances(sqlite3* db, int n) {
    std::string newTableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "CREATE TABLE IF NOT EXISTS " + newTableName + " ([id] INTEGER PRIMARY KEY AUTOINCREMENT, [code] TEXT UNIQUE)";
    char* err_msg = nullptr;

    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &err_msg) != SQLITE_OK) {
        std::cerr << "Error while creating the table of IDs" << err_msg << std::endl;
        sqlite3_free(err_msg);
    }
}

// Fonction pour insérer une correspondance dans la table
void inserer_correspondance(sqlite3* db, int id, const std::string& permutation, int n) {
    std::string newTableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "INSERT INTO " + newTableName + " (id, code) VALUES (?, ?)";
    sqlite3_stmt* stmt;

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Error while preparing insert: " << sqlite3_errmsg(db) << std::endl;
        return;
    }

    if (sqlite3_bind_int(stmt, 1, id) != SQLITE_OK) {
        std::cerr << "Error while  binding id: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return;
    }

    if (sqlite3_bind_text(stmt, 2, permutation.c_str(), -1, SQLITE_STATIC) != SQLITE_OK) {
        std::cerr << "Error while binding diagram: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return;
    }

    if (sqlite3_step(stmt) != SQLITE_DONE) {
        std::cerr << "Insert error: " << sqlite3_errmsg(db) << std::endl;
    }

    sqlite3_finalize(stmt);
}

// Fonction pour extraire les diagrammes de la table n cordes
int extraire_permutations(sqlite3* db, std::vector<std::pair<int, std::vector<int>>>& permutations, int n) {
    
    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT [id], [code] FROM " + tableName;
    sqlite3_stmt* stmt;

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Error preparing the request: " << sqlite3_errmsg(db) << std::endl;
        return 1;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int id = sqlite3_column_int(stmt, 0);
        std::string permutation_text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        std::vector<int> permutation;
        std::stringstream ss(permutation_text);
        int num;
        while (ss >> num) {
            permutation.push_back(num);
        }
        permutations.push_back(std::make_pair(id, permutation));
    }

    sqlite3_finalize(stmt);
return 0;
}

int main() {
    // Début de la mesure du temps
    // auto start = std::chrono::high_resolution_clock::now();

    int n;
    std::cout << "Please enter the desired number of chords (degree of the cocycles) : n = ";
    std::cin >> n;
    
       {//First checking that the n-chord table doesn't already exist in idV.db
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

    if (tableExists) {
        std::cerr << "Error: table '" << tableName << "' already exists in "
                  << checkdb << "; aborting." << std::endl;
        return 1;
    }
   //std::cout << "[DEBUG] Table does not exist, continuing." << std::endl;
}
 
   
    // Ouvrir la base de données source
    sqlite3* db_source;
    if (sqlite3_open("V.db", &db_source)) {
        std::cerr << "Error while opening the database of V diagrams (V.db): " << sqlite3_errmsg(db_source) << std::endl;
        return 1;
    }

    // Extraire les permutations de la table FilteredPermutations
    std::vector<std::pair<int, std::vector<int>>> permutations;
    int test = extraire_permutations(db_source, permutations, n);
    // Fermer la base de données source
    sqlite3_close(db_source);
    
    if (test==1) {
    std::cerr << "Please check that V.db contains the " << n << "-chord table. Aborting." << std::endl;
    return 1;}
    
    // Ouvrir (ou créer) la base de données cible pour les correspondances
    sqlite3* db_target;
    if (sqlite3_open("idV.db", &db_target)) {
        std::cerr << "Error while opening the database of IDs (idV.db): " << sqlite3_errmsg(db_target) << std::endl;
        return 1;
    }

    // Créer la table des correspondances
    creer_table_correspondances(db_target, n);

    // Insérer les permutations et leurs id dans la table des correspondances
    for (const auto& pair : permutations) {
        int id = pair.first;
        std::string permutation_str = permutation_to_string(pair.second);
        inserer_correspondance(db_target, id, permutation_str, n);
    }

    // Fermer la base de données cible
    sqlite3_close(db_target);

    // Fin de la mesure du temps
    // auto end = std::chrono::high_resolution_clock::now();
    // std::chrono::duration<double> elapsed = end - start;

    // std::cout << "Temps d'exécution: " << elapsed.count() << " secondes." << std::endl;
std::cout << "Id codes for " << n << "-chord V diagrams successfully stored in idV.db." << std::endl;
    return 0;
}

