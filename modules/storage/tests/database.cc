#include <ladybyte/storage.h>
#include <ladybyte/platform/file.h>
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <chrono>
#include <optional>

using namespace ladybyte::storage;
namespace {
  Database open(std::string_view app,std::string_view name) {
    std::optional<Result<Database>> result;
    Database::openUser(app,name,[&](Result<Database> value){result.emplace(std::move(value));});
    REQUIRE(result);
    INFO((result->has_value()?"opened":result->error().message));
    REQUIRE(result->has_value());
    return std::move(**result);
  }
  struct TestStorage {
    std::string app="org.ladybyte.storage.t"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    ~TestStorage() {
      auto dir=ladybyte::platform::files::applicationStorageDirectory(app);
      if(dir) {std::error_code ec;std::filesystem::remove_all(dir->path(),ec);}
      auto second=ladybyte::platform::files::applicationStorageDirectory(app+".other");
      if(second) {std::error_code ec;std::filesystem::remove_all(second->path(),ec);}
    }
  };
}
TEST_CASE("Typed SQL bindings preserve Unicode, blobs, NULL and 64-bit values") {
  auto db=Database::memory(); REQUIRE(db);
  REQUIRE(db->execute("CREATE TABLE vocab (id INTEGER, text TEXT, score REAL, data BLOB, note TEXT)"));
  const std::string text="مرحبا café 中文";
  const Blob blob{std::byte{0},std::byte{255},std::byte{0}};
  const std::array<Value,5> values{std::int64_t(9223372036854775806LL),text,1.25,blob,nullptr};
  REQUIRE(db->execute("INSERT INTO vocab VALUES (?,?,?,?,?)",values)==1);
  auto rows=db->query("SELECT * FROM vocab"); REQUIRE(rows);
  REQUIRE(rows->size()==1); REQUIRE(rows->front().size()==5);
  for(unsigned i=0;i<values.size();++i)CHECK(rows->front()[i].value==values[i]);
  CHECK(rows->front()[1].name=="text");
  REQUIRE(db->execute("INSERT INTO vocab VALUES (1,'',0,zeroblob(0),NULL)"));
  auto empty=db->query("SELECT text,data FROM vocab WHERE id=1");
  REQUIRE(empty); CHECK(empty->front()[0].value==Value(std::string{})); CHECK(empty->front()[1].value==Value(Blob{}));
}
TEST_CASE("SQL injection-shaped data is bound and additional statements rejected") {
  auto db=Database::memory();REQUIRE(db);
  REQUIRE(db->execute("CREATE TABLE items (text TEXT)"));
  const std::array<Value,1> value{std::string("x'); DROP TABLE items; --")};
  REQUIRE(db->execute("INSERT INTO items VALUES (?); -- comment",value));
  CHECK_FALSE(db->execute("INSERT INTO items VALUES ('extra'); DROP TABLE items"));
  CHECK_FALSE(db->execute("INSERT INTO items VALUES (?)"));
  CHECK_FALSE(db->execute("ATTACH DATABASE ':memory:' AS other"));
  auto rows=db->query("SELECT text FROM items");REQUIRE(rows);REQUIRE(rows->size()==1);
  CHECK(rows->front()[0].value==value[0]);
}
TEST_CASE("Native user databases persist and app/profile names isolate data") {
  TestStorage fixture;
  {
    auto db=open(fixture.app,"learner");
    REQUIRE(db.execute("CREATE TABLE words (id INTEGER PRIMARY KEY, word TEXT NOT NULL)"));
    REQUIRE(db.execute("BEGIN"));
    const std::array<Value,1> value{std::string("lernen")};
    REQUIRE(db.execute("INSERT INTO words(word) VALUES (?)",value));
    CHECK(db.lastInsertRowId()==1);
    bool busy=false;
    db.flush([&](auto r){busy=!r&&r.error().code==ErrorCode::Busy;});
    CHECK(busy);
    REQUIRE(db.execute("COMMIT"));
    bool durable=false;db.flush([&](auto r){durable=bool(r);});CHECK(durable);
    REQUIRE(db.execute("BEGIN"));REQUIRE(db.execute("INSERT INTO words VALUES(2,'gone')"));
    REQUIRE(db.execute("ROLLBACK"));
  }
  auto next=open(fixture.app,"learner");
  auto rows=next.query("SELECT word FROM words");
  REQUIRE(rows);REQUIRE(rows->size()==1);
  CHECK(rows->front()[0].value==Value(std::string("lernen")));
  auto otherProfile=open(fixture.app,"another");
  CHECK_FALSE(otherProfile.query("SELECT word FROM words"));
  auto otherApp=open(fixture.app+".other","learner");
  CHECK_FALSE(otherApp.query("SELECT word FROM words"));
}
TEST_CASE("Invalid app IDs and path-like names are rejected before touching storage") {
  for(auto id:{"../app","org..example","org/example","org.example.",":memory:"}) {
    bool called=false;
    Database::openUser(id,"data",[&](auto r){called=true;REQUIRE_FALSE(r);CHECK(r.error().code==ErrorCode::InvalidArgument);});
    CHECK(called);
  }
  for(auto name:{"../data","A","data.sqlite","/tmp/data",""}) {
    bool called=false;
    Database::openUser("org.ladybyte.test",name,[&](auto r){called=true;REQUIRE_FALSE(r);CHECK(r.error().code==ErrorCode::InvalidArgument);});
    CHECK(called);
  }
}
TEST_CASE("FTS5 and relational constraints work in the common engine") {
  auto db=Database::memory();REQUIRE(db);
  REQUIRE(db->execute("CREATE VIRTUAL TABLE vocab USING fts5(word)"));
  REQUIRE(db->execute("INSERT INTO vocab VALUES ('language learning')"));
  auto rows=db->query("SELECT word FROM vocab WHERE vocab MATCH 'learning'");
  REQUIRE(rows);CHECK(rows->size()==1);
  REQUIRE(db->execute("CREATE TABLE parent (id INTEGER PRIMARY KEY)"));
  REQUIRE(db->execute("CREATE TABLE child (parent_id INTEGER REFERENCES parent(id))"));
  CHECK_FALSE(db->execute("INSERT INTO child VALUES (42)"));
}
