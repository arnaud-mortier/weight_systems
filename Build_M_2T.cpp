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

// Fonction pour convertir une permutation en une chaîne unique
std::string permutation_to_string(const std::vector<int>& perm) {
    std::ostringstream oss;
    for (int num : perm) {
        oss << num;
    }
    return oss.str();
}

// Fonction pour extraire les codes de Gauss spectateurs
void extraire_permutations(sqlite3* db, std::vector<std::vector<int>>& permutations, int n) {
    
    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT [code] FROM " + tableName;
    sqlite3_stmt* stmt;

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Error in preparing the request while extracting a code: " << sqlite3_errmsg(db) << std::endl;
        return;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        std::string permutation_text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        std::vector<int> permutation;
        std::stringstream ss(permutation_text);
        int num;
        while (ss >> num) {
            permutation.push_back(num);
        }
        permutations.push_back(permutation);
    }

    sqlite3_finalize(stmt);
}


// Fonction pour obtenir le rang d'un V
int obtenir_rang_permutation(sqlite3* db, const std::string& permutation_str, int n) {
    std::string tableName = "[" + std::to_string(n) + " chords]";
    std::string sql = "SELECT [id] FROM " + tableName + " WHERE [code] = ?;";
    
    sqlite3_stmt* stmt;
    int id = -1;

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Error in preparing the request while getting the rank of a V diagram: " << sqlite3_errmsg(db) << std::endl;
        return -1;
    }

    if (sqlite3_bind_text(stmt, 1, permutation_str.c_str(), -1, SQLITE_STATIC) != SQLITE_OK) {
        std::cerr << "Binding error while getting the rank of a V diagram: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return -1;
    }

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        id = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return id;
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
        std::cerr << "Warning: the Matrix.db has no " << n <<"-chord relations yet. Proceeding to build the 2T relations anyway but you will have nothing more (especially no 1T)." << sqlite3_errmsg(db) << std::endl;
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

int OddFact (int m) {
return (m==0) || (m==1) ? 1 : ((2*m)-1)*OddFact(m-1);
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
        std::cerr << "b Failed to prepare statement: " << sqlite3_errmsg(db) << std::endl;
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


int main() {
    int n,p;
    std::cout << "Please enter the desired number of chords (degree of the cocycles) : n = " << std::flush;
    std::cin >> n;
    p = 1+2*(n-2); //n cordes au total donc n-2 cordes spectatrices de chaque 2T relation ; p est la taille des codes de Gauss à n-2 cordes. C'est aussi le nombre de segments délimités par les 2*(n-2) extrémités de cordes spectatrices.
    
    //First safeguard: check that all the required diagram tables are present, namely here CD.db, V.db and idV.db with n-chords. We will only check idV.db since it cannot exist without the other two.
    
{   //First checking that the n-chord table does exist in idV.db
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

     
    
    
    
     // Second safeguard: check that the n-chord 1T part of Matrix.db hasn't been built already
    
{        const char* relations = "2T";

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
    
    

    
    
    
    
    
    // Variables d'entrée
    int row, col, nonzero;
    row = OddFact(n-2)*p*(p+1); // nombre de diagrammes de base à n-2 cordes * nombre de choix pour la zone où se trouve la queue de la relation à 2 termes * nombre de choix pour la tête.
    const char* Vpath = "V.db";
    col = getNumberOfVs(Vpath, n) + 1; // nombre de V-diags à n cordes
    nonzero = 2*row; // 2 termes non nuls par ligne.
    std::cout << "We are about to add " << row << " rows to the "<<  n << "-chord table of the Matrix.db. " << std::endl;

    // Initialisation de la matrice creuse
    const char* persopath = "Matrix.db";
    int cpt = getMaxRowFromDatabase(persopath, n) + 1;
    Eigen::SparseMatrix<int> M(cpt+row, col);
    M.reserve(nonzero);
    //int cpt = 1;

    // Ouverture de la base de données source
    sqlite3* db_base;
    if (sqlite3_open("CD.db", &db_base)) {
        std::cerr << "Error while opening the database of chord diagrams (CD.db): " << sqlite3_errmsg(db_base) << std::endl;
        return 1;
    }

    // Extraction des permutations de la table Base
    std::vector<std::vector<int>> permutations;
    extraire_permutations(db_base, permutations, n-2);

    
    // Fermeture de la base de données source
    sqlite3_close(db_base);

    // Ouverture de la base de données des correspondances
    sqlite3* db_correspondances;
    if (sqlite3_open("idV.db", &db_correspondances)) {
        std::cerr << "Error while opening the database of IDs (idV.db): " << sqlite3_errmsg(db_correspondances) << std::endl;
        return 1;
    }

    std::vector<int> K(p), J(p + 5);
    K[0] = 0; J[0] = 0;
    
    for (const auto& L : permutations) {
        for (int i = 1; i <= p; ++i) {
            for (int j = i; j <= p; ++j) {
                for (int m = 1; m < p; ++m) {
                        K[m] = L[m]+3*(L[m]+1>i)+(L[m]+1>j);
                        //std::string realK = permutation_to_string(K); std::cout << "K = " << realK << " " << i << " " << j << std::endl;
                }
                for (int m = 1; m < i; ++m) J[m] = K[m];
                J[i] = i+1; J[i+1] = i;
                J[i+2] = j+3;
                for (int m = i+3; m < j+3; ++m) J[m] = K[m - 3];
                J[j + 3] = i+2;
                for (int m = j + 4; m <= p + 3; ++m) J[m] = K[m - 4];                 
                J[p+4] = i+1;
                
                std::string permutation_str = permutation_to_string(J);
                int id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                if (id == -1) {std::cout << "X" <<  permutation_str << " " << i<<  j << " " << cpt << " " << id << " " << std::endl;
                }
                if (id != -1) {
                                //std::cout << "on rentre " << cpt << " " << id << std::endl;
                    M.coeffRef(cpt, id)++;
                }
                
                J[i+2] = i; J[i] = i+2;
                J[i+1] = j+3; J[j+3] = i+1;
                J[p+4] = i;
                permutation_str = permutation_to_string(J);
                id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                if (id == -1) std::cout << "X" << std::endl; //std::cout << permutation_str << " " << i<<  j << " " << cpt << " " << id << " " << std::endl;
                if (id != -1) {
                                //std::cout << "on rentre " << cpt << " " << id << std::endl;
                    M.coeffRef(cpt, id)++;
                }
                
                cpt++;
                
                //On a fini la première 2T, où le V est situé avant l'extrémité
                for (int m = i+3; m < j+3; ++m) {J[J[m]]=m-2;  J[m-2] = J[m];}   
                J[j+2] = i; J[i] = j+2;              
                J[j+3] = j+1; J[j+1] = j+3;
                J[p+4] = j+2;

                permutation_str = permutation_to_string(J);
                id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                if (id == -1) std::cout << "X" << std::endl; //std::cout << permutation_str << " " << i<<  j << " " << cpt << " " << id << " " << std::endl;
                if (id != -1) {
                                //std::cout << "on rentre " << cpt << " " << id << std::endl;
                    M.coeffRef(cpt, id)++;
                }    
                
                J[i] = j+1; J[j+1] = i;
                J[j+2] = j+3; J[j+3] = j+2;
                J[p+4] = j+1;
                
                permutation_str = permutation_to_string(J);
                id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                if (id == -1) std::cout << "X" << std::endl; //std::cout << permutation_str << " " << i<<  j << " " << cpt << " " << id << " " << std::endl;
                if (id != -1) {
                //std::cout << "on rentre " << cpt << " " << id << std::endl;
                    M.coeffRef(cpt, id)++;
                }    
                
                cpt++;
                
            }
        }
    }

    // Fermeture de la base de données des correspondances
    sqlite3_close(db_correspondances);

  
 // Ouverture (ou création) de la base de données cible pour la matrice
    sqlite3* db_matrice = nullptr;
    if (sqlite3_open("Matrix.db", &db_matrice)) {
        std::cerr << "Error while opening the Matrix database (Matrix.db): " << sqlite3_errmsg(db_matrice) << std::endl;
        return 1;
    }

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

    std::cout << "Matrix.db successfully extended with 2T relations." << std::endl; 
    return 0;
}
