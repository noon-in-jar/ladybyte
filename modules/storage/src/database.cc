#include "connection.h"
#include <algorithm>
#include <limits>
#include <utility>
#include <type_traits>

namespace ladybyte::storage {
  namespace detail {
    Error sqliteError(sqlite3* db, int code) {
      auto primary=code&255;
      auto kind=primary==SQLITE_BUSY||primary==SQLITE_LOCKED?ErrorCode::Busy:
        primary==SQLITE_FULL?ErrorCode::Quota:
        primary==SQLITE_TOOBIG?ErrorCode::TooLarge:ErrorCode::Database;
      return {kind,db?sqlite3_errmsg(db):sqlite3_errstr(code),code};
    }
    bool asciiAlpha(char c) { return (c>='a'&&c<='z')||(c>='A'&&c<='Z'); }
    bool digit(char c) { return c>='0'&&c<='9'; }
    bool validAppId(std::string_view id) {
      if(id.empty()||id.size()>200)return false;
      bool start=true, dot=false;
      for(char c:id) {
        if(start) {if(!asciiAlpha(c))return false;start=false;continue;}
        if(c=='.'){start=true;dot=true;}
        else if(!asciiAlpha(c)&&!digit(c)&&c!='-'&&c!='_')return false;
      }
      return dot&&!start;
    }
    bool validName(std::string_view name) {
      return !name.empty()&&name.size()<=80&&
        ((name.front()>='a'&&name.front()<='z')||digit(name.front()))&&
        std::ranges::all_of(name,[](char c){return (c>='a'&&c<='z')||digit(c)||c=='-'||c=='_';});
    }
    static int authorize(void*,int action,const char*,const char*,const char*,const char*) {
      // A user database cannot attach external databases or write a VACUUM
      // INTO destination. Extension loading is disabled at compilation.
      return action==SQLITE_ATTACH||action==SQLITE_DETACH?SQLITE_DENY:SQLITE_OK;
    }
    void Connection::protect(){sqlite3_set_authorizer(db,authorize,nullptr);}
    Result<std::shared_ptr<Connection>> Connection::open(std::string_view path,bool memory) {
      auto c=std::make_shared<Connection>();
      int flags=SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_PRIVATECACHE;
      if(!memory) flags|=SQLITE_OPEN_NOFOLLOW;
      auto rc=sqlite3_open_v2(std::string(path).c_str(),&c->db,flags,nullptr);
      if(rc!=SQLITE_OK)return std::unexpected(sqliteError(c->db,rc));
      sqlite3_extended_result_codes(c->db,1);
      sqlite3_db_config(c->db,SQLITE_DBCONFIG_DEFENSIVE,1,nullptr);
      sqlite3_db_config(c->db,SQLITE_DBCONFIG_TRUSTED_SCHEMA,0,nullptr);
      c->protect();
#ifndef __EMSCRIPTEN__
      sqlite3_busy_timeout(c->db,2000);
#endif
      rc=sqlite3_exec(c->db,"PRAGMA foreign_keys=ON; PRAGMA synchronous=FULL;",nullptr,nullptr,nullptr);
      if(rc!=SQLITE_OK)return std::unexpected(sqliteError(c->db,rc));
      return c;
    }
  }

  namespace {
    using Statement = std::unique_ptr<sqlite3_stmt,decltype(&sqlite3_finalize)>;
    Error invalid(std::string message){return {ErrorCode::InvalidArgument,std::move(message)};}
    Result<Statement> prepare(const std::shared_ptr<detail::Connection>& c,std::string_view sql,
                             std::span<const Value> parameters) {
      if(!c)return std::unexpected(invalid("Database handle is closed"));
      if(c->flushing)return std::unexpected(Error{ErrorCode::Busy,"Database flush is in progress"});
      if(sql.empty()||sql.contains('\0')||sql.size()>=std::numeric_limits<int>::max())
        return std::unexpected(invalid("Expected one nonempty SQL statement"));
      sqlite3_stmt* raw=nullptr;const char* tail=nullptr;
      auto rc=sqlite3_prepare_v3(c->db,sql.data(),int(sql.size()),0,&raw,&tail);
      Statement statement(raw,sqlite3_finalize);
      if(rc!=SQLITE_OK)return std::unexpected(detail::sqliteError(c->db,rc));
      if(!raw)return std::unexpected(invalid("Expected one SQL statement"));
      // Parse the remaining bytes before executing anything. Comments and
      // whitespace are permitted; additional SQL statements are rejected.
      if(tail<sql.data()+sql.size()) {
        sqlite3_stmt* extra=nullptr;
        rc=sqlite3_prepare_v3(c->db,tail,int(sql.data()+sql.size()-tail),0,&extra,nullptr);
        Statement rest(extra,sqlite3_finalize);
        if(rc!=SQLITE_OK||extra)return std::unexpected(invalid("Only one SQL statement is allowed"));
      }
      if(parameters.size()!=std::size_t(sqlite3_bind_parameter_count(raw)))
        return std::unexpected(invalid("SQL parameter count does not match"));
      int index=0;
      for(const auto& v:parameters) {
        ++index;
        rc=std::visit([&](const auto& value)->int {
          using T=std::decay_t<decltype(value)>;
          if constexpr(std::is_same_v<T,std::nullptr_t>)return sqlite3_bind_null(raw,index);
          else if constexpr(std::is_same_v<T,std::int64_t>)return sqlite3_bind_int64(raw,index,value);
          else if constexpr(std::is_same_v<T,double>)return sqlite3_bind_double(raw,index,value);
          else if constexpr(std::is_same_v<T,std::string>)
            return sqlite3_bind_text64(raw,index,value.data(),value.size(),SQLITE_TRANSIENT,SQLITE_UTF8);
          else if(value.empty())return sqlite3_bind_zeroblob(raw,index,0);
          else return sqlite3_bind_blob64(raw,index,value.data(),value.size(),SQLITE_TRANSIENT);
        },v);
        if(rc!=SQLITE_OK)return std::unexpected(detail::sqliteError(c->db,rc));
      }
      return statement;
    }
    Value read(sqlite3_stmt* stmt,int i) {
      switch(sqlite3_column_type(stmt,i)) {
        case SQLITE_INTEGER:return std::int64_t(sqlite3_column_int64(stmt,i));
        case SQLITE_FLOAT:return sqlite3_column_double(stmt,i);
        case SQLITE_TEXT: {
          auto* p=reinterpret_cast<const char*>(sqlite3_column_text(stmt,i));
          return std::string(p?p:"",std::size_t(sqlite3_column_bytes(stmt,i)));
        }
        case SQLITE_BLOB: {
          auto n=sqlite3_column_bytes(stmt,i);
          if(!n)return Blob{};
          auto* p=static_cast<const std::byte*>(sqlite3_column_blob(stmt,i));
          return Blob(p,p+n);
        }
        default:return nullptr;
      }
    }
  }

  Database::Database(std::shared_ptr<detail::Connection> c):connection_(std::move(c)){}
  Database::Database(Database&&) noexcept=default;
  Database& Database::operator=(Database&&) noexcept=default;
  Database::~Database()=default;
  void Database::openUser(std::string_view appId,std::string_view name,OpenCallback callback) {
    if(!callback)return;
    if(!detail::validAppId(appId)||!detail::validName(name)) {
      callback(std::unexpected(invalid("Use a reverse-DNS app ID and a lowercase database name")));
      return;
    }
    detail::openPersistent(std::string(appId),std::string(name),std::move(callback));
  }
  Result<Database> Database::memory() {
    auto c=detail::Connection::open(":memory:",true);
    if(!c)return std::unexpected(c.error());
    return detail::Connection::complete(std::move(*c));
  }
  Result<std::int64_t> Database::execute(std::string_view sql,std::span<const Value> parameters) {
    auto stmt=prepare(connection_,sql,parameters);
    if(!stmt)return std::unexpected(stmt.error());
    const auto before=sqlite3_total_changes64(connection_->db);
    int rc;
    do {rc=sqlite3_step(stmt->get());}while(rc==SQLITE_ROW);
    if(rc!=SQLITE_DONE)return std::unexpected(detail::sqliteError(connection_->db,rc));
    return std::int64_t(sqlite3_total_changes64(connection_->db)-before);
  }
  Result<Rows> Database::query(std::string_view sql,std::span<const Value> parameters) {
    auto stmt=prepare(connection_,sql,parameters);
    if(!stmt)return std::unexpected(stmt.error());
    Rows rows;
    int rc;
    while((rc=sqlite3_step(stmt->get()))==SQLITE_ROW) {
      Row row;auto count=sqlite3_column_count(stmt->get());
      row.reserve(count);
      for(int i=0;i<count;++i)row.push_back({sqlite3_column_name(stmt->get(),i),read(stmt->get(),i)});
      rows.push_back(std::move(row));
    }
    if(rc!=SQLITE_DONE)return std::unexpected(detail::sqliteError(connection_->db,rc));
    return rows;
  }
  Result<std::int64_t> Database::lastInsertRowId() const {
    if(!connection_)return std::unexpected(invalid("Database handle is closed"));
    return std::int64_t(sqlite3_last_insert_rowid(connection_->db));
  }
  void Database::flush(FlushCallback callback) {
    if(!callback)return;
    if(!connection_){callback(std::unexpected(invalid("Database handle is closed")));return;}
    if(connection_->flushing||!sqlite3_get_autocommit(connection_->db)) {
      callback(std::unexpected(Error{ErrorCode::Busy,"Finish the current transaction or flush first"}));return;
    }
    if(connection_->key.empty()){callback({});return;}
    detail::flushPersistent(connection_,std::move(callback));
  }
}
