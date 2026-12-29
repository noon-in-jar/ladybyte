#pragma once
#include <ladybyte/storage.h>
#include <sqlite3.h>

namespace ladybyte::storage::detail {
  struct Connection {
    sqlite3* db{};
    std::string key;
    double revision{};
    bool flushing{};
    ~Connection() { if (db) sqlite3_close_v2(db); }
    void protect();
    static Result<std::shared_ptr<Connection>> open(std::string_view path, bool memory);
    static Result<Database> complete(std::shared_ptr<Connection> c) {
      return Database(std::move(c));
    }
  };

  Error sqliteError(sqlite3* db, int code);
  bool validAppId(std::string_view id);
  bool validName(std::string_view name);
  void openPersistent(std::string appId, std::string name, Database::OpenCallback callback);
  void flushPersistent(std::shared_ptr<Connection> c, Database::FlushCallback callback);
}
