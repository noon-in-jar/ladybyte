#include "connection.h"
#include <ladybyte/platform/file.h>

namespace ladybyte::storage::detail {
  void openPersistent(std::string appId,std::string name,Database::OpenCallback callback) {
    auto fail=[&](std::string message){callback(std::unexpected(Error{ErrorCode::Unavailable,std::move(message)}));};
    auto base=platform::files::applicationStorageDirectory(appId);
    if(!base){fail(base.error().message);return;}
    auto folder=base->child("databases");
    if(!folder){fail(folder.error().message);return;}
    auto created=folder->createDirectories();
    if(!created){fail(created.error().message);return;}
#if !defined(_WIN32)
    // Restrict the dedicated database directory, including journal sidecars,
    // to the current OS user even if their umask permits public reads.
    std::error_code permissions;
    std::filesystem::permissions(folder->path(),std::filesystem::perms::owner_all,
        std::filesystem::perm_options::replace,permissions);
    if(permissions){fail(permissions.message());return;}
#endif
    auto file=folder->child("db-"+name+".sqlite3");
    if(!file){fail(file.error().message);return;}
    // Checking existence validates containment, including symbolic links.
    auto exists=file->exists();
    if(!exists){fail(exists.error().message);return;}
    auto path=file->path().u8string();
    auto result=Connection::open(std::string_view(reinterpret_cast<const char*>(path.data()),path.size()),false);
    if(!result){callback(std::unexpected(result.error()));return;}
    (*result)->key=std::move(name);
    callback(Connection::complete(std::move(*result)));
  }
  void flushPersistent(std::shared_ptr<Connection> c,Database::FlushCallback callback) {
    const auto rc=sqlite3_db_cacheflush(c->db);
    if(rc!=SQLITE_OK)callback(std::unexpected(sqliteError(c->db,rc)));
    else callback({});
  }
}
