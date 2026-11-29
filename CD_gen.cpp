#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <sqlite3.h>
#include <cstdlib>

// Fonction pour exécuter une requête SQL et récupérer les résultats
static int callback(void* data, int argc, char** argv, char** azColName) {
    std::vector<std::pair<int, std::string>>* results =
        static_cast<std::vector<std::pair<int, std::string>>*>(data);
    if (argc >= 2 && argv[0] && argv[1]) {
        // Cas SELECT [id], [code]
        results->emplace_back(std::stoi(argv[0]), argv[1]);
    } else if (argc == 1 && argv[0]) {
        // Cas SELECT name FROM sqlite_master
        results->emplace_back(0, argv[0]);
    }
    return 0;
}

// Fonction pour générer un vecteur à partir d'un code et d'une valeur i
std::vector<int> generateVector(const std::string& code, int i, int n) {
    std::vector<int> result(2 * n + 1, 0);

    std::istringstream iss(code);
    std::vector<int> codeNumbers;
    int num;
    while (iss >> num) {
        codeNumbers.push_back(num);
    }

    for (int k = 2; k <= i; ++k) {
        result[k] = codeNumbers[k - 1];
    }
    for (int k = i + 1; k <= 2*n; ++k) {
        result[k] = codeNumbers[k - 2];
    }
    for (int k = 2; k <= 2 * n; ++k) {
        if (result[k] > i - 2) {
            result[k] += 2;
        } else {
            result[k] += 1;
        }
    }
    
    result[1] = i; result[i] = 1; result[0]=0;
    return result;
}

// Fonction pour convertir un vecteur en une chaîne de caractères avec des espaces entre les nombres
std::string vectorToString(const std::vector<int>& vec) {
    std::ostringstream oss;
    for (size_t i = 0; i < vec.size(); ++i) {
        if (i != 0) {
            oss << " ";
        }
        oss << vec[i];
    }
    return oss.str();
}

int main() {
    sqlite3* db;
    char* zErrMsg = 0;
    int rc;

    // Ouvrir la base de données
    rc = sqlite3_open("CD.db", &db);
    if (rc) {
        std::cerr << "Unable to open the database of chord diagrams CD.db" << sqlite3_errmsg(db) << std::endl;
        return 1;
    }

    // Déterminer le dernier étage existant dans la base
    int dernierEtage = -1; // -1 signifie : base vide (aucune table "x cordes")
    {
        std::string sql = "SELECT name FROM sqlite_master WHERE type='table' AND name LIKE '% chords'";
        std::vector<std::pair<int, std::string>> tables;
        rc = sqlite3_exec(db, sql.c_str(), callback, &tables, &zErrMsg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error: " << zErrMsg << std::endl;
            sqlite3_free(zErrMsg);
            sqlite3_close(db);
            return 1;
        }
        for (const auto& [id, name] : tables) {
            // Le nom est de la forme "k cordes" : extraire k
            size_t pos = name.find(" chords");
            if (pos != std::string::npos && pos > 0) {
                int k = std::atoi(name.substr(0, pos).c_str());
                if (k > dernierEtage) dernierEtage = k;
            }
        }
    }

    int n = dernierEtage + 1;

    // Demander confirmation à l'utilisateur
    if (dernierEtage < 0) {
        std::cout << "The database is empty. Would you like to initiate it with the 0-chord diagram? (y/n) : ";
    } else {
        std::cout << "The database is currently built up to " << n - 1
                  << "-chord diagrams, would you like to extend it with " << n
                  << "-chord diagrams ? (y/n) : ";
    }
    std::string reponse;
    std::getline(std::cin, reponse);
    if (reponse != "y" && reponse != "Y" && reponse != "yes" && reponse != "Yes") {
        std::cout << "Aborting." << std::endl;
        sqlite3_close(db);
        return 0;
    }

    if (n == 0) {
        // Créer la nouvelle table "0 cordes"
        std::string newTableName = "[" + std::to_string(0) + " chords]";
        std::string sql = "CREATE TABLE IF NOT EXISTS " + newTableName + " ([id] INTEGER PRIMARY KEY AUTOINCREMENT, [code] TEXT)";
        rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &zErrMsg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error: " << zErrMsg << std::endl;
            sqlite3_free(zErrMsg);
            sqlite3_close(db);
            return 1;
        }

        // Insérer les nouveaux vecteurs dans la table "0 cordes"
        sql = "INSERT INTO " + newTableName + " ([code]) VALUES ('0')";
        rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &zErrMsg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error: " << zErrMsg << std::endl;
            sqlite3_free(zErrMsg);
        }
    }
    else {
        // Récupérer les permutations de la table "n-1 cordes"
        std::string tableName = "[" + std::to_string(n - 1) + " chords]";
        std::string sql = "SELECT [id], [code] FROM " + tableName;

        std::vector<std::pair<int, std::string>> results;
        rc = sqlite3_exec(db, sql.c_str(), callback, &results, &zErrMsg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error: " << zErrMsg << std::endl;
            sqlite3_free(zErrMsg);
            sqlite3_close(db);
            return 1;
        }

        // Débogage : afficher les codes récupérés
        //for (const auto& [id, code] : results) {
        //    std::cout << "ID: " << id << ", Code: " << code << std::endl;
        //}
        
                // Créer la nouvelle table "n cordes" si elle n'existe pas déjà
        std::string newTableName = "[" + std::to_string(n) + " chords]";
        sql = "CREATE TABLE IF NOT EXISTS " + newTableName + " ([id] INTEGER PRIMARY KEY AUTOINCREMENT, [code] TEXT)";
        rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &zErrMsg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error: " << zErrMsg << std::endl;
            sqlite3_free(zErrMsg);
            sqlite3_close(db);
            return 1;
        }

        // Préparer la requête d'insertion une seule fois
        sqlite3_stmt* stmt = nullptr;
        sql = "INSERT INTO " + newTableName + " ([code]) VALUES (?1)";
        rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            std::cerr << "Error while preparing the request: " << sqlite3_errmsg(db) << std::endl;
            sqlite3_close(db);
            return 1;
        }

        // Démarrer la transaction
        sqlite3_exec(db, "BEGIN TRANSACTION", nullptr, nullptr, &zErrMsg);

        for (const auto& [id, code] : results) {
            for (int i = 2; i <= 2 * n; ++i) {
                std::vector<int> newVector = generateVector(code, i, n);
                std::string newCode = vectorToString(newVector);

                sqlite3_bind_text(stmt, 1, newCode.c_str(), -1, SQLITE_TRANSIENT);
                rc = sqlite3_step(stmt);
                if (rc != SQLITE_DONE) {
                    std::cerr << "Insert/binding error: " << sqlite3_errmsg(db) << std::endl;
                }
                sqlite3_reset(stmt);   // réutilisable immédiatement
                sqlite3_clear_bindings(stmt);
            }
        }

        // Valider la transaction
        sqlite3_exec(db, "COMMIT", nullptr, nullptr, &zErrMsg);
        if (zErrMsg) {
            std::cerr << "COMMIT error: " << zErrMsg << std::endl;
            sqlite3_free(zErrMsg);
        }
        sqlite3_finalize(stmt);
        
    }

    // Fermer la base de données
    sqlite3_close(db);
    std::cout << "Success!" << std::endl;
    return 0;
}
