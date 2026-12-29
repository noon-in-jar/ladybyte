#include <ladybyte/storage.h>
#include <emscripten.h>
#include <array>

using namespace ladybyte::storage;
EM_JS(void, report_probe, (int code), { Module.onProbe(code); });

extern "C" EMSCRIPTEN_KEEPALIVE void lb_storage_probe(int mode) {
  Database::openUser("org.ladybyte.webprobe","learner",[mode](Result<Database> opened) {
    if(!opened){report_probe(10+int(opened.error().code));return;}
    auto db=std::make_shared<Database>(std::move(*opened));
    if(mode==0) {
      if(!db->execute("CREATE TABLE IF NOT EXISTS words(word TEXT PRIMARY KEY)")){report_probe(21);return;}
      const std::array<Value,1> input{std::string("مرحبا")};
      if(!db->execute("INSERT INTO words VALUES (?)",input)){report_probe(22);return;}
      db->flush([db](auto result){report_probe(result?0:30+int(result.error().code));});
      return;
    }
    auto rows=db->query("SELECT word FROM words");
    if(!rows||rows->size()!=1||rows->front()[0].value!=Value(std::string("مرحبا"))) {
      report_probe(41);return;
    }
    Database::openUser("org.ladybyte.webprobe","learner",[db](Result<Database> second) {
      if(!second){report_probe(42);return;}
      auto stale=std::make_shared<Database>(std::move(*second));
      if(!db->execute("INSERT INTO words VALUES ('first')")||
         !stale->execute("INSERT INTO words VALUES ('stale')")){report_probe(43);return;}
      db->flush([stale,db](auto result) {
        if(!result){report_probe(44);return;}
        stale->flush([stale](auto conflict) {
          if(conflict||conflict.error().code!=ErrorCode::Conflict){report_probe(45);return;}
          Database::openUser("org.ladybyte.webprobe","learner",[](Result<Database> reopened) {
            if(!reopened){report_probe(46);return;}
            auto rows=reopened->query("SELECT word FROM words ORDER BY rowid");
            report_probe(rows&&rows->size()==2&&rows->back()[0].value==Value(std::string("first"))?0:47);
          });
        });
      });
    });
  });
}
int main() {return 0;}
