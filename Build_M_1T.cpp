#include "done_table.hpp"

#include <cstdio>
#include <cstdlib>

#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <sqlite3.h>
#include <chrono>
#include <Eigen/Sparse>
#include <cassert>

// Fonction pour extraire les V de la table n cordes
void extraire_permutations(sqlite3* db, std::vector<std::pair<int, std::vector<int>>>& permutations, int n) {
    
    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT [id], [code] FROM " + tableName;
    sqlite3_stmt* stmt;

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Error in preparing the request while extracting a code: " << sqlite3_errmsg(db) << std::endl;
        return;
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
}

//Fonction pour récupérer le rang de la prochaine équation à écrire
int getMaxRowFromDatabase(const char* dbPath, int n) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    int maxRow = 0;

    if (sqlite3_open(dbPath, &db) != SQLITE_OK) {
        std::cerr << "Can't open database: " << sqlite3_errmsg(db) << std::endl;
        return -1;
    }

    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT MAX(row) FROM " + tableName;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0) != SQLITE_OK) {
        std::cerr << "The Matrix.db has no " << n <<"-chord relations yet, probably as intended. Proceeding to build the 1T relations."  << std::endl;
        sqlite3_close(db);
        return -1;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        maxRow = sqlite3_column_int(stmt, 0);
    } else {
        std::cerr << "Failed to get max row: " << sqlite3_errmsg(db) << std::endl;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);

    return maxRow;
}



//Fonction pour récupérer le nombre de V-diags
int getNumberOfVs(const char* dbPath, int m) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    int Vnum = 0;

    if (sqlite3_open(dbPath, &db) != SQLITE_OK) {
        std::cerr << "Can't open database: " << sqlite3_errmsg(db) << std::endl;
        return -1;
    }
    
    std::string tableName = "[" + std::to_string(m) + " chords]";
    std::string sql = "SELECT MAX([id]) FROM " + tableName;
    
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, 0) != SQLITE_OK) {
        std::cerr << "Failed to prepare statement: " << sqlite3_errmsg(db) << std::endl;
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


// Fonction principale
int main() {
    // Variables d'entrée
    int n;
    std::cout << "Please enter the desired number of chords (degree of the cocycles) : n = ";
    std::cin >> n;
    
    //First safeguard: check that all the required diagram tables are present, namely here V.db with n-chords
    
{   //First checking that the n-chord table does exist in V.db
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

    if (!tableExists) {
        std::cerr << "Error: the list of " << n << "-chord V-diagrams hasn't been built in "
                  << checkdb << "; aborting." << std::endl;
        return 1;
    }
   //std::cout << "[DEBUG] Table does not exist, continuing." << std::endl;
}

     
    
    
    
     // Second safeguard: check that the n-chord 1T part of Matrix.db hasn't been built already
    
{    const char* relations = "1T";

    sqlite3* db_matrice = nullptr;
    if (sqlite3_open("Matrix.db", &db_matrice) != SQLITE_OK) {
        std::fprintf(stderr, "error: cannot open database: %s\n", sqlite3_errmsg(db_matrice));
        return EXIT_FAILURE;
    }

    if (!done_table::check_and_record(db_matrice, n, relations)) {
        std::fprintf(stderr, "aborting: %s-relations with %d-chord diagrams have already been recorded in Matrix.db",
                     relations, n);
        std::cout << std::endl;             
        sqlite3_close(db_matrice);
        return EXIT_FAILURE;
    }
    std::printf("recorded (%d, %s) in Done; proceeding\n", n, relations);
 }   
    
    
    
    
    
    int row, col, nonzero;
    const char* Vpath = "V.db";
    row = getNumberOfVs(Vpath, n) + 1; // nombre de V-diags à n cordes
    col=row;
    nonzero=row;

    // Initialisation de la matrice creuse
    const char* persopath = "Matrix.db";
    int cpt = getMaxRowFromDatabase(persopath, n) + 1;
    Eigen::SparseMatrix<int> M(cpt+row, col);
    M.reserve(nonzero);
    
    std::cout << "We are about to add " << row << " rows to the "<<  n << "-chord table of the Matrix.db. " << std::endl;

    
    // Ouvrir la base de données
    sqlite3* db;
    if (sqlite3_open("V.db", &db)) {
        std::cerr << "Error while opening the database of V diagrams (CD.db): " << sqlite3_errmsg(db) << std::endl;
        return 1;
    }

    // Extraire les V
    std::vector<std::pair<int, std::vector<int>>> permutations;
    extraire_permutations(db, permutations, n);

    // Fermer la base de données
    sqlite3_close(db);

    // Initialiser le vecteur V avec des zéros (plus besoin : je passe par une Sparse Matrix pour uniformiser les méthodes)
    //std::vector<int> V(ids.size()+1, 0);

    // Parcourir les permutations et tester la condition
    for (const auto& pair : permutations) {
        int id = pair.first;
        const std::vector<int>& L = pair.second;

        bool condition_met = false;
        for (size_t i = 0; i < L.size(); ++i) {
            if (L[i] == static_cast<int>(i) + 1 and abs(L[L.size() - 1]-static_cast<int>(i)) != 1) {
                condition_met = true; //std::cout << static_cast<int>(i) << " " << L[L.size() - 1]-static_cast<int>(i) << " " << abs(L[L.size() - 1]-static_cast<int>(i)) << " " << std::endl;
                break;
            }
        }

        if (condition_met) {
            M.coeffRef(cpt, id)++;
            cpt++;  
        }
    }

 // Ouverture (ou création) de la base de données cible pour la matrice
    sqlite3* db_matrice = nullptr;
    if (sqlite3_open("Matrix.db", &db_matrice)) {
        std::cerr << "Error while opening the Matrix database (Matrix.db): " << sqlite3_errmsg(db_matrice) << std::endl;
        return 1;
    }

    // Création de la table pour stocker la matrice
    std::string newTableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "CREATE TABLE IF NOT EXISTS " + newTableName + " (row INTEGER, col INTEGER, value INTEGER);";
    char* err_msg = nullptr;

    if (sqlite3_exec(db_matrice, sql.c_str(), nullptr, nullptr, &err_msg) != SQLITE_OK) {
        std::cerr << "Error while creating the table: " << err_msg << std::endl;
        sqlite3_free(err_msg);
        return 1;
    }

    // Préparation de l'insertion
    sql = "INSERT INTO " + newTableName + " (row, col, value) VALUES (?, ?, ?);";
    sqlite3_stmt* stmt_insert;

    if (sqlite3_prepare_v2(db_matrice, sql.c_str(), -1, &stmt_insert, nullptr) != SQLITE_OK) {
        std::cerr << "Error while preparing insert: " << sqlite3_errmsg(db_matrice) << std::endl;
        return 1;
    }

    // Insertion des éléments de la matrice dans la base de données
    for (int k = 0; k < M.outerSize(); ++k) {
        for (Eigen::SparseMatrix<int>::InnerIterator it(M, k); it; ++it) {
            if (sqlite3_bind_int(stmt_insert, 1, it.row()) != SQLITE_OK ||
                sqlite3_bind_int(stmt_insert, 2, it.col()) != SQLITE_OK ||
                sqlite3_bind_int(stmt_insert, 3, it.value()) != SQLITE_OK) {
                std::cerr << "Error while inserting/binding values: " << sqlite3_errmsg(db_matrice) << std::endl;
                return 1;
            }

            if (sqlite3_step(stmt_insert) != SQLITE_DONE) {
                std::cerr << "Insert error: " << sqlite3_errmsg(db_matrice) << std::endl;
                return 1;
            }

            sqlite3_reset(stmt_insert);
        }
    }

    // Finalisation de la requête d'insertion
    sqlite3_finalize(stmt_insert);

    // Fermeture de la base de données cible
    sqlite3_close(db_matrice);

    std::cout << "Matrix of 1T relations successfully stored in the database Matrix.db." << std::endl;
    
    return 0;
}

