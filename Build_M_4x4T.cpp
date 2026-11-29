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
        std::cerr << "Warning: the Matrix.db has no " << n <<"-chord relations yet. Proceeding to build the 4x4T relations anyway but you will have nothing more (in particular no 1T, no 2T)."  << std::endl;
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

int OddFact (int m) {
return (m==0) || (m==1) ? 1 : ((2*m)-1)*OddFact(m-1);
}

int main() {
    // Variables d'entrée
    int n,p;
    std::cout << "Please enter the desired number of chords (degree of the cocycles) : n = " << std::flush;
    std::cin >> n;
    if (n < 4) {
        std::cerr << "There are no 4x4T relations when n<4." << std::endl;
        return 1;
    }
    p = 1+2*(n-4); //n cordes au total donc n-4 cordes spectatrices de chaque 4x4T relation ; p est la taille des codes de Gauss à n-4 cordes. C'est aussi le nombre de segments délimités par les 2*(n-2) extrémités de cordes spectatrices.
    
    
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

     
    
    
    
     // Second safeguard: check that the n-chord 4x4T part of Matrix.db hasn't been built already
    
{        const char* relations = "4x4T";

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
    //std::cout << "cpt initialisé à " << cpt << std::endl;
    
    row = cpt + OddFact(n-4)*4*(1 + p*(p+1)*(p+2)*(p+3)*(p+4)*(p+5)/72);  // Nombre de diagrammes de base, multiplié par 4 relations, multiplié par le nombre de façons de choisir les 2 triangles
    const char* Vpath = "V.db";
    col = getNumberOfVs(Vpath, n) + 1;
    std::cout << "We are about to add " << row - cpt << " rows  to the "<<  n << "-chord table of the Matrix.db. " << std::endl;
    nonzero=16*(row-cpt);
    
     // Initialisation de la matrice creuse
    Eigen::SparseMatrix<int> M(row, col);
    M.reserve(nonzero);

    // Ouverture de la base de données source, GD, où on va chercher la liste des diagrammes ordinaires avec 4 cordes de moins que le degré visé 
    sqlite3* db_base;
    if (sqlite3_open("CD.db", &db_base)) {
        std::cerr << "Error while opening the database of chord diagrams (CD.db): " << sqlite3_errmsg(db_base) << std::endl;
        return 1;
    }

    // Extraction des permutations de la table Base
    std::vector<std::vector<int>> permutations;
    extraire_permutations(db_base, permutations, n-4);

    
    // Fermeture de la base de données source
    sqlite3_close(db_base);
    

    // Ouverture de la base de données des correspondances
    sqlite3* db_correspondances;
    if (sqlite3_open("idV.db", &db_correspondances)) {
        std::cerr << "Error while opening the database of IDs (idV.db): " << sqlite3_errmsg(db_correspondances) << std::endl;
        return 1;
    }

    // Boucles imbriquées pour traiter les permutations
    std::vector<int> K(p), J(p + 9);
    
    K[0] = 0; J[0] = 0;
    int jj, kk, aa, bb, cc;
    
    for (const auto& L : permutations) {
      for (int i = 1; i <= p; ++i) {
        for (int j = i+1; j <= p+5; ++j) {
          for (int k = j+1; k <= p+6; ++k) {
            for (int a = i+1; a <= p+4; ++a) {
              for (int b = a+1; b <= p+5; ++b) {
                for (int c = b+1; c <= p+6; ++c) {
                  if(a!=j and a!=k and a!=k+1 and b!=j and b!=k and b!=k+1 and c!=j and c!=k and c!=k+1 and c+1!=i and c+1!=j and c+1!=k) {
                  //std::cout << "i = " << i << " j = " << j << " k = " << k << " a = " << a << " b = " << b << " c = " << c << std::endl;
            

                  //Init...
                  for (int m = 1; m < p+8; ++m) {
                    J[m] = -1;
                  }
                    
                  J[i]=k; J[k]=i;
                  J[j]=k+1; J[k+1]=j;
                  J[a]=c+1; J[c+1]=a;
                  J[c]=b; J[b]=c;
                       
                  J[p+8] = k;
                  //std::string pstr = permutation_to_string(K); std::cout << pstr << std::endl;
                  //pstr = permutation_to_string(J); std::cout << pstr << std::endl;
                
                  int loccpt = 1;
                  for (int m=1; m<p+9; ++m) {
                    if (J[m]==-1) {
                    K[loccpt]=m;
                    loccpt++;
                    }                  
                  }
                  //pstr = permutation_to_string(K); std::cout << pstr << std::endl;
                  //pstr = permutation_to_string(J); std::cout << pstr << std::endl;
                
                  for (int m=1; m<p; ++m) {
                    J[K[m]]=K[L[m]];                  
                  }
                  
                
                  //std::string pstr = permutation_to_string(L); std::cout << pstr << std::endl;
                  
                  //On vient d'initialiser au diagramme 77 avec l'étoile sur le 7 de gauche, et les cordes du 7 de droite qui ne se croisent pas. Ce diagramme n'apparaît que dans la 4x4T (7+V)(7+V), avec coeff +1.
                  //std::cout << "hopla" << std::endl;
                
                  std::string permutation_str = permutation_to_string(J);
                  
                  int id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  ////if (cpt == 0) {std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << id << " " <<std::endl;}
                  if (id == -1) {std::cout << "XXX" << permutation_str << std::endl; //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  }
                  if (id != -1) {//std::cout << "ici" << cpt << " " << id << " " << M.cols()<< " " << M.rows() << std::endl;
                     M.coeffRef(cpt, id)++;
                     } //std::cout << "ici" << std::endl;
                        
                  //On croise les cordes de droite
                  J[a]=c; J[c]=a;
                  J[c+1]=b; J[b]=c+1;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  ////if (cpt == 0) {std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << id << " " <<std::endl;}
                  if (id == -1) {std::cout << "X" << std::endl; //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  }
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;
                  }
                  //int fir = M.coeff(0,533) ; 
                  //On bouge l'étoile
                  J[p+8]=c;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;
                  }
                  //int sec = M.coeff(0,243) ; 
                  //if (cpt == 0) {std::cout << fir << " " << sec << " " << std::endl;}
                  
                     
                  //On décroise à gauche
                  J[i]=k+1; J[k+1]=i;
                  J[j]=k; J[k]=j;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;
                  }
                  
                  //Attention, quand on bascule une corde sur un long trajet, e.g. pour passer de 7 à V, ça peut modifier la labellisation des extrémités des cordes de l'autre 7 ou de l'autre V. On voudrait bien recalibrer i j k a b c pour ne pas devoir changer de nomenclature à chaque fois, mais ce sont des variables muettes d'une boucle for, on ne peut pas faire ça. On doit donc garder trace des indices où se situent les extrémités des cordes chaudes. Le plus simple est sans doute de créer des variables relais (ii) jj kk aa bb cc.
                        
                  // On passe aux diagrammes 7V, qui interviennent dans 2 relations : 
                  // (7+V)(7+V) et (7+V)(Г+V).
                  
                  for (int m = c-1; m > b; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré perd en rang et fait gagner 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                  
                  //recalibrage
                  kk = J[i] - 1; //on part toujours du point de repère i
                  jj = J[kk];
                  cc = c+1; //désormais les extrémités de droite sont a, b, b+1 et cc.
                  
                  //On reconnecte correctement à droite
                  J[a]=b; J[b]=a;
                  J[b+1]=cc; J[cc]=b+1;
                  
                  J[p+8]=b;
                  
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                  }
                  
                  //On recroise à gauche
                  J[i]=kk; J[kk]=i;
                  J[jj]=kk+1; J[kk+1]=jj;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++; M.coeffRef(cpt+1, id)++;
                  }
                  
                  //On bouge l'étoile
                  J[p+8]=kk;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                  }
                        
                  //On croise à droite
                  J[a]=b+1; J[b+1]=a;
                  J[cc]=b; J[b]=cc;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++; M.coeffRef(cpt+1, id)++;
                  }
                  
                  //On passe à VV, recalibrage un poil plus subtil car pas de point de repère fixe à droite comme le i qu'on a à gauche. On commence par discuter la nécessité de redéfinir a puis on se sert de a comme point de repère.
                  
                  for (int m = kk-1; m > jj; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré perd en rang et fait gagner 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                  
                  //recalibrage
                  aa = a + (a>jj and a<kk);
                  bb = J[aa] - 1;
                  cc = J[bb];
                  kk++; //désormais les extrémités de gauche sont i, j, j+1 et k.
                  
                  //On reconnecte correctement à gauche
                  J[i]=jj; J[jj]=i;
                  J[jj+1]=kk; J[kk]=jj+1;
                  
                  J[p+8]=jj;
                  
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;M.coeffRef(cpt+2, id)++;M.coeffRef(cpt+3, id)++;
                  }
                  
                  //On décroise à droite
                  J[aa]=bb; J[bb]=aa;
                  J[cc]=bb+1; J[bb+1]=cc;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;M.coeffRef(cpt+2, id)--;M.coeffRef(cpt+3, id)--;
                  }
                  
                  //On bouge l'étoile
                  J[p+8]=bb;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;M.coeffRef(cpt+2, id)++;M.coeffRef(cpt+3, id)++;
                  }
                        
                  //On croise à gauche
                  J[i]=jj+1; J[jj+1]=i;
                  J[jj]=kk; J[kk]=jj;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;M.coeffRef(cpt+2, id)--;M.coeffRef(cpt+3, id)--;
                  }
                  
                  
                  //On passe à V7, recalibrage facile.
                  
                  for (int m = bb+2; m < cc; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        
                  //recalibrage
                  jj = J[i] - 1; //on part toujours du point de repère i
                  kk = J[jj];
                  cc--; //désormais les extrémités de droite sont a, b, c et c+1.
                  
                  //On reconnecte correctement à droite
                  J[aa]=cc; J[cc]=aa;
                  J[cc+1]=bb; J[bb]=cc+1;
                  
                  J[p+8]=cc;
                  
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+3, id)--;
                  }
                  
                  //On décroise à gauche
                  J[i]=jj; J[jj]=i;
                  J[kk]=jj+1; J[jj+1]=kk;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;M.coeffRef(cpt+3, id)++;
                  }
                  
                  //On bouge l'étoile
                  J[p+8]=jj;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+3, id)--;
                  }
                        
                  //On décroise à droite
                  J[aa]=cc+1; J[cc+1]=aa;
                  J[bb]=cc; J[cc]=bb;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;M.coeffRef(cpt+3, id)++;
                  }
                  
                  //fir = M.coeff(0,533) ; sec = M.coeff(0,243) ; 
                  //if (cpt == 0) {std::cout << fir << " " << sec << " " << std::endl;}
                  
                              
                          cpt++;
                  
                  
                  //On passe à (7+V)(Г+V)
                  //A commencer par VГ.
                  
                  for (int m = cc-1; m > bb; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                  for (int m = bb-1; m > aa; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré perd en rang et fait gagner 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        
                  //recalibrage
                  jj = J[i]; //on part toujours du point de repère i
                  kk = J[jj+1];
                  bb++; cc++;  //désormais les extrémités de droite sont a, a+1, b, et c.
                  
                  //On reconnecte correctement à droite
                  J[aa+1]=bb; J[bb]=aa+1;
                  
                  J[p+8]=jj;
                  
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                  }
                  
                  //On croise à droite
                  J[aa]=bb; J[bb]=aa;
                  J[cc]=aa+1; J[aa+1]=cc;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                  }
                  
                  //On bouge l'étoile
                  J[p+8]=aa;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                  }
                        
                  //On croise à gauche
                  J[i]=jj+1; J[jj+1]=i;
                  J[jj]=kk; J[kk]=jj;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                  }
                  
                  //On continue (termine) (7+V)(Г+V)
                  //Avec 7Г.
                  
                  for (int m = jj+2; m < kk; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        
                  //recalibrage
                  aa = aa - (aa>jj+1 and aa<kk);
                  bb = J[aa];
                  cc = J[aa+1];
                  kk--;  //désormais les extrémités de gauche sont i, jj, kk, et kk+1
                  
                  //On reconnecte correctement à gauche
                  J[i]=kk; J[kk]=i;
                  J[jj]=kk+1; J[kk+1]=jj;
                  
                  J[p+8]=aa;
                  
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;
                  }
                  
                  //On croise à gauche
                  J[i]=kk; J[kk]=i;
                  J[jj]=kk+1; J[kk+1]=jj;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;
                  }
                  
                  //On bouge l'étoile
                  J[p+8]=kk;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;
                  }
                        
                  //On décroise à droite
                  J[aa]=cc; J[cc]=aa;
                  J[aa+1]=bb; J[bb]=aa+1;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;
                  }
                  
                  cpt++;
                  
                  //On embraye sur (Г+V)(Г+V) avec ГГ et ГV
                  //ГГ est le moins loin.
                  
                  for (int m = kk-1; m > jj; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                  for (int m = jj-1; m > i; --m) {J[J[m]]=m+1;  J[m+1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré perd en rang et fait gagner 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        
                  //recalibrage
                  aa = aa + (aa>i and aa<kk);
                  cc = J[aa];
                  bb = J[aa+1];
                  jj++;kk++;  //désormais les extrémités de gauche sont i, i+1, jj, et kk
                  
                  //On reconnecte correctement à gauche
                  J[i]=jj; J[jj]=i;
                  J[kk]=i+1; J[i+1]=kk;
                  
                  J[p+8]=i;
                  
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;
                  }
                  
                  //On croise à droite
                  J[aa]=bb; J[bb]=aa;
                  J[cc]=aa+1; J[aa+1]=cc;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;
                  }
                  
                  //On bouge l'étoile
                  J[p+8]=aa;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;
                  }
                        
                  //On décroise à gauche
                  J[i]=kk; J[kk]=i;
                  J[i+1]=jj; J[jj]=i+1;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;
                  }
                  
                  
                  //ГV pour finir cette relation
                  
                  for (int m = aa+2; m < bb; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        
                  //recalibrage
                  kk = J[i];
                  jj = J[i+1];
                  bb--;  //désormais les extrémités de droite sont aa, bb, bb+1, et cc
                  
                  //On reconnecte correctement à droite
                  J[aa]=bb; J[bb]=aa;
                  J[cc]=bb+1; J[bb+1]=cc;
                  
                  J[p+8]=bb;
                  
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                  }
                  
                  //On croise à gauche
                  J[i]=jj; J[jj]=i;
                  J[kk]=i+1; J[i+1]=kk;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "Xk" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                  }
                  
                  //On bouge l'étoile
                  J[p+8]=i;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "Xj" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;M.coeffRef(cpt+1, id)--;
                  }
                        
                  //On croise à droite
                  J[aa]=bb; J[bb]=aa;
                  J[bb+1]=cc; J[cc]=bb+1;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "Xi" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;M.coeffRef(cpt+1, id)++;
                  }
                  
                  cpt++;
                  
                  
                  //Г7 seul manquant pour la dernière relation
                  
                  for (int m = bb+2; m < cc; ++m) {J[J[m]]=m-1;  J[m-1] = J[m];}
                        //boucle for à reprendre lorsqu'une corde du carré gagne en rang et fait perdre 1 aux autres. Les bornes de la boucle sont dans le langage du diagramme source.
                        
                  //recalibrage
                  kk = J[i+1];
                  jj = J[i];
                  cc--;  //désormais les extrémités de droite sont aa, bb, bb+1, et cc
                  
                  //On reconnecte correctement à droite
                  J[cc]=bb; J[bb]=cc;
                  J[aa]=cc+1; J[cc+1]=aa;
                  
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "X" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;
                  }
                  
                  //On croise à droite
                  J[aa]=cc; J[cc]=aa;
                  J[bb]=cc+1; J[cc+1]=bb;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "Xk" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;
                  }
                  
                  //On bouge l'étoile
                  J[p+8]=cc;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "Xj" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)++;
                  }
                        
                  //On décroise à gauche
                  J[i]=kk; J[kk]=i;
                  J[i+1]=jj; J[jj]=i+1;
                  permutation_str = permutation_to_string(J);
                  id = obtenir_rang_permutation(db_correspondances, permutation_str, n);
                  if (id == -1) {std::cout << "Xi" << std::endl;} //std::cout << permutation_str << " " << i<<  j << k << a << b << c << " " << cpt << " " << id << " " << -1 << std::endl;
                  if (id != -1) {
                     M.coeffRef(cpt, id)--;
                  }
                  
                  cpt++;
                 
                  
                }
              }
            }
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
        if (it.value()!=0) {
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
    }

    // Finalisation de la requête d'insertion
    sqlite3_finalize(stmt_insert);

    // Fermeture de la base de données cible
    sqlite3_close(db_matrice);

    std::cout << "Matrix.db successfully extended with 4x4T relations." << std::endl;
   
  return 0;
}
