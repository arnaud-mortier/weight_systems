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

// Fonction pour extraire les permutations de la table Base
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

int OddFact (int m) {
return (m==0) || (m==1) ? 1 : ((2*m)-1)*OddFact(m-1);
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
        std::cerr << "Warning: the Matrix.db has no " << n <<"-chord relations yet. Proceeding to build the 16T and 28T relations anyway but you will have nothing more (in particular no 1T, no 2T)." << std::endl;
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


int main() {
    // Variables d'entrée
    int n,p;
    std::cout << "Please enter the desired number of chords (degree of the cocycles) : n = " << std::flush;
    std::cin >> n;
    p = 1+2*(n-3); //n cordes au total donc n-3 cordes spectatrices de chaque 16T ou 28T relation ; p est la taille des codes de Gauss à n-3 cordes. C'est aussi le nombre de segments délimités par les 2*(n-3) extrémités de cordes spectatrices.
    
    {   //First checking that the n-chord table does exist in idV.db (and therefore in CD.db and V.db, unless the user has completely messed up the files.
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

     
    
    
    
     // Second safeguard: check that the n-chord 16-28T part of Matrix.db hasn't been built already
    
{        const char* relations = "16-28T";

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
    const char* persopath = "Matrix.db";
    int cpt = getMaxRowFromDatabase(persopath, n) + 1;
    
    row = cpt + OddFact(n-3)*6*((p*(p+1)*(p+2)*(p+3))/24); // Le nombre de diagrammes de base, multiplié par 6 relations, multiplié par le nombre de façons de choisir les 4 sommets du carré.
    const char* Vpath = "V.db";
    col = getNumberOfVs(Vpath, n) + 1;
    std::cout << "We are about to add " << row - cpt << " rows  to the "<<  n << "-chord table of the Matrix.db. " << std::endl;

    // Initialisation de la matrice creuse
    Eigen::SparseMatrix<int> M(row, col);
    nonzero = (row-cpt)*22 ;
    M.reserve(nonzero);
    
    

    // Ouverture de la base de données source
    sqlite3* db_base;
    if (sqlite3_open("CD.db", &db_base)) {
        std::cerr << "Error while opening CD.db" << sqlite3_errmsg(db_base) << std::endl;
        return 1;
    }

    // Extraction des permutations de la table Base
    std::vector<std::vector<int>> permutations;
    extraire_permutations(db_base, permutations, n-3);

    // Fermeture de la base de données source
    sqlite3_close(db_base);

    // Ouverture de la base de données des correspondances
    sqlite3* db_correspondances;
    if (sqlite3_open("idV.db", &db_correspondances)) {
        std::cerr << "Error while opening idV.db" << sqlite3_errmsg(db_correspondances) << std::endl;
        return 1;
    }

    // Boucles imbriquées pour traiter les permutations
    std::vector<int> K(p), J(p + 7); //JJ(n+7);
    //JJ garde J en mémoire quand on a plusieurs directions de modifications naturelles
    //Après réflexion, mieux vaut quelques petites modifs, quitte à faire de petits allers retours, qu'un restockage de l'intégralité des coeffs dans une chaîne tampon.
    K[0] = 0; J[0] = 0;
    
    for (const auto& L : permutations) {
        for (int i = 1; i <= p; ++i) {
            for (int j = i; j <= p; ++j) {
                for (int k = j; k <= p; ++k) {
                    for (int l = k; l <= p; ++l) {

                        //Le П
                        for (int m = 1; m < p; ++m) {
                            K[m] = L[m] + 2 * (L[m] + 1 > i) + (L[m] + 1 > j) + (L[m] + 1 > k) + 2 * (L[m] + 1 > l);
                        }
                        //test debug de K
                        //std::string test = permutation_to_string(K);
                        //if (id == -1) {std::cout << "X" << std::endl;} //std::cout << i << " " << j << " " << k << " " << l << " " << test << std::endl;
                        //if (id == -1) {std::cout << "X" << std::endl;} //std::cout << K[0] << " " << K[1] << " " << K[2] << std::endl;
                        
                        for (int m = 1; m < i; ++m) J[m] = K[m];
                        J[i] = j + 2;
                        J[i + 1] = l + 4;
                        for (int m = i + 2; m <= j + 1; ++m) J[m] = K[m - 2];
                        J[j + 2] = i;
                        for (int m = j + 3; m <= k + 2; ++m) J[m] = K[m - 3];
                        J[k + 3] = l + 5;
                        for (int m = k + 4; m <= l + 3; ++m) J[m] = K[m - 4];
                        J[l + 4] = i + 1;
                        J[l + 5] = k + 3;
                        for (int m = l + 6; m <= p + 5; ++m) J[m] = K[m - 6];
                        
                        J[p+6] = i;
                        //Le 4e П dans Extended Rels, avec le V en haut à gauche
                        std::string permutation_str = permutation_to_string(J);
                        int id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} 
                        //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        J[p+6] = l+4;
                        //Le 1er П (seconde direction, avec le V en haut à droite)
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::coutstd::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        //Le 2e П
                        J[j + 2] = i + 1;
                        J[l + 4] = i;
                        J[i + 1] = j + 2;
                        J[i] = l + 4;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::coutstd::cout << permutation_str << " ici " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        //Le 3e П
                        J[p+6]=i;
                        J[i]=j+2;
                        J[j+2]=i;
                        J[k + 3] = l + 4;
                        J[i + 1] = l + 5;
                        J[l + 4] = k + 3;
                        J[l + 5] = i + 1;
                        
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::coutstd::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        //À partir du 3e П on se dirige naturellement vers le 3e N. Pas le 4e car on commence toujours par rejoindre celui qui n'est pas croisé canoniquement pour limiter les manips au moment du changement de V.
                        //Le 3e N                       
                        for (int m = l+3; m > k+3; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré perd en rang et fait gagner 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[i+1]=k+4; J[k+4]=i+1;
                        J[k+3]=l+5; J[l+5]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::coutstd::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+3, id)++;
                        }
                        
                        //Le 4e N   
                        J[i+1]=k+3; J[k+3]=i+1;
                        J[k+4]=l+5; J[l+5]=k+4;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+3, id)--;
                        }
                        
                        //Le 1er N   
                        J[p+6]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+3, id)++;
                        }
                        
                        //Le 2e N   
                        J[i]=k+3; J[k+3]=i;
                        J[i+1]=j+2; J[j+2]=i+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+3, id)--;
                        }
                        
                        //À partir du 2e N on se dirige naturellement vers le 2e U.
                        
                        //Le 2e U  
                        for (int m = i+2; m < j+2; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[i]=j+2; J[j+2]=i;
                        J[k+3]=j+1; J[j+1]=k+3;
                        
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+3, id)--;M.coeffRef(cpt+4, id)--;M.coeffRef(cpt+5, id)--;
                        }
                                               
                        
                        //Le 1er U              
                        J[i]=j+1; J[j+1]=i;
                        J[k+3]=j+2; J[j+2]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+3, id)++;M.coeffRef(cpt+4, id)++;M.coeffRef(cpt+5, id)++;
                        }
                       
                        //Le 4e U   
                        J[p+6]=j+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+3, id)--;M.coeffRef(cpt+4, id)--;M.coeffRef(cpt+5, id)--;
                        }
                        
                        //Le 3e U   
                        J[k+4]=j+2; J[j+2]=k+4;
                        J[k+3]=l+5; J[l+5]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+3, id)++;M.coeffRef(cpt+4, id)++;M.coeffRef(cpt+5, id)++;
                        }
                        
                        
                        //À partir du 3e U on se dirige naturellement vers le 3e И.
                        
                        //Le 3e И  
                        for (int m = k+5; m < l+5; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source. 
                        J[l+5]=j+2; J[j+2]=l+5;
                        J[k+3]=l+4; J[l+4]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+5, id)++;
                        }
                        
                        //Le 4e И  
                        J[l+4]=j+2; J[j+2]=l+4;
                        J[k+3]=l+5; J[l+5]=k+3; 
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+5, id)--;
                        }
                        
                        //Le 1er И 
                        J[p+6]=l+4;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+5, id)++;
                        }
                        
                        //Le 2e И 
                        J[i]=j+2; J[j+2]=i;
                        J[l+4]=j+1; J[j+1]=l+4;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+5, id)--;
                        }
                        
                        
                        cpt++;
                        
                        // fin de la première 16T (||). On entame la 16T X. 
                        
                        //À partir du 2e И il est naturel d'aller au 4e aphal.
                        //Le 4e aphal                       
                        for (int m = j+3; m < k+3; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[i]=k+3; J[k+3]=i;
                        J[k+2]=l+5; J[l+5]=k+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+4, id)--;
                        }
                        
                        //Le 3e aphal
                        J[i]=k+2; J[k+2]=i;
                        J[k+3]=l+5; J[l+5]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+4, id)++;
                        }
                        
                        //Le 2e aphal
                        J[p+6]=k+2;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+4, id)--;
                        }
                        
                        //Le 1er aphal
                        J[k+3]=l+4; J[l+4]=k+3;
                        J[l+5]=j+1; J[j+1]=l+5;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+4, id)++;
                        }
                        
                        //On passe du 1er aphal au 2e gamma, non sans larmes car la boucle for de transition utilisée jusqu'ici se complexifie.
                        
                        //Le 2e gamma  
                        //ATTENTION ce gamma a des signes inversés (apparaît avec signe - dans la 16T X)
                        for (int m = l+3; m > k+3; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        for (int m = k+1; m > j+1; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré perd en rang et fait gagner 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[p+6]=k+3;
                        J[i]=k+3; J[k+3]=i;
                        J[j+1]=l+5; J[l+5]=j+1;
                        J[j+2]=k+4; J[k+4]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+3, id)++;
                        }
                        
                        //Le 1er gamma
                        J[j+2]=l+5; J[l+5]=j+2;
                        J[j+1]=k+4; J[k+4]=j+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+3, id)--;
                        }
                        
                        //Le 4e gamma
                        J[p+6]=j+1;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+3, id)++;
                        }
                        
                        //Le 3e gamma
                        J[k+4]=i; J[i]=k+4;
                        J[k+3]=j+1; J[j+1]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+3, id)--;
                        }
                        
                        
                        //On passe du 3e gamma au 2e alpha.
                        
                        //Le 2e alpha                      
                        for (int m = k+2; m > j+2; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        for (int m = j; m > i; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré perd en rang et fait gagner 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[p+6]=j+2;
                        J[j+3]=l+5; J[l+5]=j+3;
                        J[j+2]=i+1; J[i+1]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+2, id)--;
                        }
                        
                        //Le 1er alpha
                        J[j+2]=i; J[i]=j+2;
                        J[i+1]=k+4; J[k+4]=i+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+2, id)++;
                        }
                        
                        //Le 4e alpha
                        J[p+6]=i;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+2, id)--;
                        }
                        
                        //Le 3e alpha
                        J[j+3]=i; J[i]=j+3;
                        J[l+5]=j+2; J[j+2]=l+5;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+2, id)++;
                        }
                        
                                                
                        //On passe du 3e alpha au 4e tabouret :-)
                        
                        //Le 4e tabouret 
                        for (int m = j+4; m < k+4; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        for (int m = k+5; m < l+5; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[k+3]=i; J[i]=k+3;
                        J[l+5]=i+1; J[i+1]=l+5;
                        J[j+2]=l+4; J[l+4]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        //Le 3e tabouret
                        J[l+4]=i+1; J[i+1]=l+4;
                        J[j+2]=l+5; J[l+5]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        //Le 2e tabouret
                        J[p+6]=l+4;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        //Le 1er tabouret
                        J[l+4]=i; J[i]=l+4;
                        J[k+3]=i+1; J[i+1]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        
                        cpt++;
                        
                        // 16T X terminée ! On passe à la =.
                        //À partir du 1er tabouret il est naturel d'aller au 2e Z
                        //Le 2e Z                       
                        for (int m = i+2; m < j+2; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[j+2]=k+3; J[k+3]=j+2;
                        J[j+1]=l+5; J[l+5]=j+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+2, id)++;
                        }
                        
                        
                        //Le 1er Z
                        J[j+1]=k+3; J[k+3]=j+1;
                        J[j+2]=l+5; J[l+5]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+2, id)--;
                        }
                        
                        //Le 4e Z
                        J[p+6]=j+1;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+2, id)++;
                        }
                        
                        //Le 3e Z
                        J[l+5]=i; J[i]=l+5;
                        J[j+2]=l+4; J[l+4]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+2, id)--;
                        }
                        
                        //optimisation du chemin : on va faire Z - C inversé - S - C, ça limite les montées descentes.
                        
                        //À partir du 3e Z on rejoint le 1er C inversé. Attention ça remonte !
                        //Le 1er C inversé
                        for (int m = j+3; m < k+3; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[p+6]=k+2;
                        J[k+3]=l+4; J[l+4]=k+3;
                        J[j+1]=k+2; J[k+2]=j+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+2, id)--;M.coeffRef(cpt+3, id)--;
                        }
                        
                        
                        //Le 2e C inversé
                        J[k+3]=l+5; J[l+5]=k+3;
                        J[l+4]=i; J[i]=l+4;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+2, id)++;M.coeffRef(cpt+3, id)++;
                        }
                        
                        //Le 3e C inversé
                        J[p+6]=l+4;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+2, id)--;M.coeffRef(cpt+3, id)--;
                        }
                        
                        //Le 4e C inversé
                        J[k+2]=l+5; J[l+5]=k+2;
                        J[j+1]=k+3; J[k+3]=j+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+2, id)++;M.coeffRef(cpt+3, id)++;
                        }
                        
                        
                        //À partir du 4e C inversé on rejoint le 4e S. Attention ça descend !
                        //Le 4e S    
                        for (int m = l+3; m > k+3; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}                    
                        for (int m = k+1; m > j+1; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}                    
                        for (int m = j; m > i; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré perd en rang et fait gagner 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[p+6]=i;
                        J[i+1]=l+5; J[l+5]=i+1;
                        J[k+4]=i; J[i]=k+4;
                        J[j+2]=k+3; J[k+3]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        //Le 3e S
                        J[k+3]=i; J[i]=k+3;
                        J[j+2]=k+4; J[k+4]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        //Le 2e S
                        J[p+6]=k+3;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        //Le 1er S
                        J[k+3]=i+1; J[i+1]=k+3;
                        J[l+5]=i; J[i]=l+5;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        //Du 1er S au 1er C.
                        
                        //Le 1er C                
                        for (int m = k+2; m > j+2; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}              
                        //boucle for à reprendre lorsqu'une corde du carré perd en rang et fait gagner 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        J[p+6]=j+2;
                        J[j+2]=i+1; J[i+1]=j+2;
                        J[j+3]=k+4; J[k+4]=j+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                        }
                        
                        //Le 2e C
                        J[l+5]=i+1; J[i+1]=l+5;
                        J[j+2]=i; J[i]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                        }
                        
                        //Le 3e C
                        J[p+6]=i;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                        }
                        
                        //Le 4e C
                        J[j+2]=k+4; J[k+4]=j+2;
                        J[j+3]=i; J[i]=j+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                        }
                        
                        cpt++;
                        
                        //C'est fini pour le 16T =. On embraye avec la première 28T, celle des coins haut gauche et bas gauche
                                                
                        // le 5e coin inf gauche
                        for (int m = i+2; m < j+2; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.      
                        J[p+6]=j+2;   
                        J[i]=j+2; J[j+2]=i;
                        J[k+4]=j+3; J[j+3]=k+4;
                        J[j+1]=l+5; J[l+5]=j+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "Xverif" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                        }
                        
                        // le 3e coin inf gauche          
                        J[p+6]=j+1;   
                        J[i]=j+1; J[j+1]=i;
                        J[j+2]=l+5; J[l+5]=j+2;
                        J[k+4]=j+3; J[j+3]=k+4;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                        }
                        
                        // le 1er coin inf gauche     
                        J[p+6]=j+2;   
                        J[j+3]=l+5; J[l+5]=j+3;
                        J[k+4]=j+2; J[j+2]=k+4;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                        }
                        
                        // le 6e coin inf gauche 
                        J[p+6]=j+1;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                        }
                        
                        // le 4e coin inf gauche     
                        J[p+6]=j+2;   
                        J[i]=j+2; J[j+2]=i;
                        J[k+4]=j+1; J[j+1]=k+4;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                        }
                        
                        // le 2e coin inf gauche    
                        J[p+6]=j+1;    
                        J[i]=j+3; J[j+3]=i; 
                        J[j+2]=l+5; J[l+5]=j+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                        }
                        
                        //fin du coin inf gauche !
                        
                        //coin sup gauche, dans l'ordre 2 4 1 6 3 5
                        //coin sup gauche 2 
                        for (int m = j; m > i; --m) {J[J[m]]=m+2;  J[m+2] = J[m];}
                        //Exception : deux cordes descendent et font monter les autres. Ne pas copier coller à la légère.     
                        J[p+6]=i;    
                        J[i]=k+4; J[k+4]=i; 
                        J[j+3]=i+2; J[i+2]=j+3;
                        J[l+5]=i+1; J[i+1]=l+5;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) std::cout << "X" << std::endl; 
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        // coin sup gauche 4     
                        J[p+6]=i+1;   
                        J[j+3]=i+1; J[i+1]=j+3;
                        J[l+5]=i+2; J[i+2]=l+5;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        // coin sup gauche 1 
                        J[j+3]=i; J[i]=j+3;
                        J[i+1]=k+4; J[k+4]=i+1; 
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        
                        // coin sup gauche 6   
                        J[p+6]=i; 
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        
                        // coin sup gauche 3  
                        J[i+2]=k+4; J[k+4]=i+2;
                        J[l+5]=i+1; J[i+1]=l+5; 
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        // coin sup gauche 5   
                        J[p+6]=i+1;
                        J[j+3]=i+1; J[i+1]=j+3;
                        J[l+5]=i; J[i]=l+5;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                                               
                        cpt++;
                        
                        //Fin de la 28T "gauche".
                        
                        //On enchaîne avec la 28T "bas", avec le coin inf droit.
                        //On commence avec le 4e coin inférieur droit et on va les faire dans l'ordre 4 2 6 3 1 5 avec signes +++---.
                        
                        //coin inf droit 4 
                        for (int m = i+3; m < j+3; ++m) {J[J[m]]=m-2;  J[m-2] = J[m];}
                        for (int m = j+4; m < k+4; ++m) {J[J[m]]=m-2;  J[m-2] = J[m];}
                        //Exceptionnel : (deux fois de suite,) deux cordes montent et font descendre les autres
                        J[p+6]=k+3;   
                        J[i]=k+3; J[k+3]=i;
                        J[k+4]=j+1; J[j+1]=k+4;
                        J[k+2]=l+5; J[l+5]=k+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) std::cout << "X" << std::endl; 
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                        }
                        
                        // le 2e coin inf droit 
                        J[p+6]=k+2;   
                        J[i]=k+2; J[k+2]=i;
                        J[k+3]=l+5; J[l+5]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                        }
                        
                        // le 6e coin inf droit     
                        J[p+6]=k+3;   
                        J[k+4]=l+5; J[l+5]=k+4;
                        J[k+3]=j+1; J[j+1]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                        }
                        
                        // le 3e coin inf droit 
                        J[p+6]=k+2;   
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                        }
                        
                        // le 1er coin inf droit     
                        J[p+6]=k+3;   
                        J[k+2]=j+1; J[j+1]=k+2; 
                        J[i]=k+3; J[k+3]=i;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                        }
                        
                        // le 5e coin inf droit    
                        J[p+6]=k+2;    
                        J[i]=k+4; J[k+4]=i;
                        J[k+3]=l+5; J[l+5]=k+3;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                        }
                                          
                        cpt++;
                        
                       
                        //Fin du coin inf droit et donc de la 28T "bas".              
                        //On passe à la 28T "droit", ne reste que le coin sup droit, on commence par le 5e.
                        for (int m = k+5; m < l+5; ++m) {J[J[m]]=m-2;  J[m-2] = J[m];}
                        //Exceptionnel : (deux fois de suite,) deux cordes montent et font descendre les autres
                        J[p+6]=l+3;    
                        J[j+1]=l+3; J[l+3]=j+1;
                        J[k+2]=l+4; J[l+4]=k+2;
                        J[i]=l+5; J[l+5]=i;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        
                        //coin sup droit 4
                        J[p+6]=l+4;    
                        J[l+4]=i; J[i]=l+4;
                        J[k+2]=l+5; J[l+5]=k+2;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        //coin sup droit 6
                        J[l+3]=i; J[i]=l+3;
                        J[j+1]=l+4; J[l+4]=j+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        //coin sup droit 2
                        J[p+6]=l+3;    
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)--;
                        }
                        
                        //coin sup droit 3
                        J[k+2]=l+4; J[l+4]=k+2;
                        J[j+1]=l+5; J[l+5]=j+1;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        //coin sup droit 1
                        J[p+6]=l+4;    
                        J[k+2]=l+3; J[l+3]=k+2;
                        J[l+4]=i; J[i]=l+4;
                        permutation_str = permutation_to_string(J);
                        id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                        if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << l << " " << cpt << " " << id << " " << std::endl;
                        if (id != -1) {
                            M.coeffRef(cpt, id)++;
                        }
                        
                        //Fin de la dernière 28T.
                                          
                        cpt++;
                      
                        
                        
                    }
                }
            }
        }
    }

    // Fermeture de la base de données des correspondances
    sqlite3_close(db_correspondances);

    // Ouverture (ou création) de la base de données cible pour la matrice
    sqlite3* db_matrice;
    if (sqlite3_open("Matrix.db", &db_matrice)) {
        std::cerr << "Error while opening Matrix.db" << sqlite3_errmsg(db_matrice) << std::endl;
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
        if (it.value()!=0) {
            if (sqlite3_bind_int(stmt_insert, 1, it.row()) != SQLITE_OK ||
                sqlite3_bind_int(stmt_insert, 2, it.col()) != SQLITE_OK ||
                sqlite3_bind_int(stmt_insert, 3, it.value()) != SQLITE_OK) {
                std::cerr << "Error while binding values: " << sqlite3_errmsg(db_matrice) << std::endl;
                return 1;
            }

            if (sqlite3_step(stmt_insert) != SQLITE_DONE) {
                std::cerr << "Error while doing final insert: " << sqlite3_errmsg(db_matrice) << std::endl;
                return 1;
            }

            sqlite3_reset(stmt_insert);
            }
        }
    }

    // Finalisation de la requête d'insertion
    sqlite3_finalize(stmt_insert);

    // Fermeture de la base de données cible
    sqlite3_close(db_matrice);

    std::cout << "Matrix.db successfully extended with 16T and 28T relations." << std::endl;
    return 0;
}
