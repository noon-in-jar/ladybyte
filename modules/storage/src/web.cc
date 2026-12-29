#include "connection.h"
#include <emscripten.h>
#include <limits>
#include <unordered_map>
#include <memory>

namespace ladybyte::storage::detail {
  namespace {
    constexpr sqlite3_int64 limit=64*1024*1024;
    struct PendingOpen { std::string key; Database::OpenCallback callback; };
    struct PendingFlush { std::shared_ptr<Connection> connection; Database::FlushCallback callback; };
    std::unordered_map<int,PendingOpen> opens;
    std::unordered_map<int,PendingFlush> flushes;
    int next=0;
    int token() {
      do {next=next==std::numeric_limits<int>::max()?1:next+1;}
      while(opens.contains(next)||flushes.contains(next));
      return next;
    }
    Error browserError(int code) {
      switch(code) {
        case 2:return {ErrorCode::Conflict,"Database changed elsewhere; reopen and reconcile before saving"};
        case 3:return {ErrorCode::Quota,"Browser storage quota exceeded"};
        case 4:return {ErrorCode::Database,"Invalid persisted SQLite database"};
        case 5:return {ErrorCode::TooLarge,"Web database snapshots are limited to 64 MiB"};
        default:return {ErrorCode::Unavailable,"Browser persistent storage is unavailable"};
      }
    }
    EM_JS_DEPS(lb_storage_strings,"$UTF8ToString");
    EM_JS(void, lb_storage_read, (int token,const char* key), {
      const id=UTF8ToString(key);
      Promise.resolve().then(()=>Module.storage.read(id)).then(record=>{
        if(record.bytes.length>64*1024*1024)throw {storageCode:5};
        const size=record.bytes.length;
        const ptr=size?Module._lb_storage_alloc(size):0;
        if(size&&!ptr)throw {storageCode:5};
        if(size)HEAPU8.set(record.bytes,ptr);
        return {ptr,size,revision:record.revision};
      }).then(
        record=>{try {Module._lb_storage_opened(token,0,record.ptr,record.size,record.revision);}
          finally {Module._lb_flush?.();}},
        error=>{try {Module._lb_storage_opened(token,error?.storageCode||1,0,0,0);}
          finally {Module._lb_flush?.();}});
    });
    EM_JS(void, lb_storage_write, (int token,const char* key,double revision,const void* bytes,int size), {
      const id=UTF8ToString(key);
      // Copy before returning to C++; SQLite owns and frees the original
      // buffer immediately. The transaction persists this immutable snapshot.
      let snapshot;
      try {snapshot=HEAPU8.slice(bytes,bytes+size);}
      catch(error){Promise.resolve().then(()=>{
        try {Module._lb_storage_flushed(token,5,0);}finally {Module._lb_flush?.();}
      });return;}
      Promise.resolve().then(()=>Module.storage.write(id,revision,snapshot)).then(
        next=>{try {Module._lb_storage_flushed(token,0,next);}
          finally {Module._lb_flush?.();}},
        error=>{try {Module._lb_storage_flushed(token,error?.storageCode||1,0);}
          finally {Module._lb_flush?.();}});
    });
  }

  extern "C" EMSCRIPTEN_KEEPALIVE void* lb_storage_alloc(int size) {
    if(size<=0||size>limit)return nullptr;
    return sqlite3_malloc64(size);
  }
  extern "C" EMSCRIPTEN_KEEPALIVE void lb_storage_opened(int token,int status,unsigned char* data,int size,double revision) {
    std::unique_ptr<unsigned char,decltype(&sqlite3_free)> bytes(data,sqlite3_free);
    auto pending=opens.extract(token);
    if(pending.empty())return;
    auto& p=pending.mapped();
    if(status){p.callback(std::unexpected(browserError(status)));return;}
    if(size<0||size>limit||(size&&!data)) {
      p.callback(std::unexpected(browserError(5)));return;
    }
    auto connection=Connection::open(":memory:",true);
    if(!connection){p.callback(std::unexpected(connection.error()));return;}
    auto c=std::move(*connection);
    if(size) {
      // SQLite takes ownership, including on failure with FREEONCLOSE.
      // SQLite implements deserialize via an internal ATTACH. Only the
      // trusted restore operation bypasses the caller-facing authorizer.
      sqlite3_set_authorizer(c->db,nullptr,nullptr);
      auto rc=sqlite3_deserialize(c->db,"main",bytes.release(),size,size,
          SQLITE_DESERIALIZE_FREEONCLOSE|SQLITE_DESERIALIZE_RESIZEABLE);
      c->protect();
      if(rc==SQLITE_OK)rc=sqlite3_exec(c->db,"SELECT name FROM sqlite_schema LIMIT 1",nullptr,nullptr,nullptr);
      if(rc!=SQLITE_OK){p.callback(std::unexpected(sqliteError(c->db,rc)));return;}
    }
    c->key=std::move(p.key);c->revision=revision;
    p.callback(Connection::complete(std::move(c)));
  }
  extern "C" EMSCRIPTEN_KEEPALIVE void lb_storage_flushed(int token,int status,double revision) {
    auto pending=flushes.extract(token);
    if(pending.empty())return;
    auto& p=pending.mapped();
    p.connection->flushing=false;
    if(status){p.callback(std::unexpected(browserError(status)));return;}
    p.connection->revision=revision;
    p.callback({});
  }
  void openPersistent(std::string appId,std::string name,Database::OpenCallback callback) {
    auto id=token();
    auto& p=opens.emplace(id,PendingOpen{appId+":"+name,std::move(callback)}).first->second;
    lb_storage_read(id,p.key.c_str());
  }
  void flushPersistent(std::shared_ptr<Connection> c,Database::FlushCallback callback) {
    sqlite3_int64 size=0;
    // Query the size without allocating a snapshot first.
    sqlite3_serialize(c->db,"main",&size,SQLITE_SERIALIZE_NOCOPY);
    if(size<0||size>limit){callback(std::unexpected(browserError(5)));return;}
    std::unique_ptr<unsigned char,decltype(&sqlite3_free)> bytes(
        sqlite3_serialize(c->db,"main",&size,0),sqlite3_free);
    if(size<0||size>limit||(size&&!bytes)){callback(std::unexpected(browserError(5)));return;}
    auto id=token();c->flushing=true;
    flushes.emplace(id,PendingFlush{c,std::move(callback)});
    lb_storage_write(id,c->key.c_str(),c->revision,bytes.get(),int(size));
  }
}
