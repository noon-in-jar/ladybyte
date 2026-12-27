#include <ladybyte/platform.h>

#include <catch2/catch_test_macros.hpp>

namespace ladybyte::platform::files {
  TEST_CASE("File resolves standard directories and app cache") {
    auto user = File::directory(Directory::User);
    auto app = File::directory(Directory::Application);
    auto cache = File::directory(Directory::Cache, "ladybyte-platform-file-test");
    REQUIRE(user);
    REQUIRE(cache);
    CHECK(user->path().is_absolute());
#ifndef __ANDROID__
    REQUIRE(app);
    CHECK(app->path().is_absolute());
    CHECK_FALSE(app->writable());
#else
    CHECK_FALSE(app);
#endif
    CHECK(cache->path().is_absolute());
    CHECK(cache->writable());
    CHECK_FALSE(File::directory(Directory::Cache));
  }

  TEST_CASE("File child paths reject absolute paths and traversal") {
    auto temp = File::directory(Directory::Temporary);
    if (!temp) FAIL(temp.error().message);
    REQUIRE(temp);
    CHECK_FALSE(temp->child("../outside"));
    CHECK_FALSE(temp->child(temp->path()));
    auto child = temp->child("ladybyte-relative-child");
    REQUIRE(child);
    std::error_code ec;
    CHECK(std::filesystem::weakly_canonical(child->path().parent_path(), ec)
      == std::filesystem::weakly_canonical(temp->path(), ec));

    auto readOnly = File::applicationDirectory(temp->path());
    REQUIRE(readOnly);
    auto nested = readOnly->child("readonly.txt");
    REQUIRE(nested);
    CHECK_FALSE(nested->writeText("denied"));
    CHECK_FALSE(nested->createDirectories());
  }

  TEST_CASE("File supports metadata, listing, copy, move and removal") {
    auto temp = File::directory(Directory::Temporary);
    if (!temp) FAIL(temp.error().message);
    REQUIRE(temp);
    auto root = temp->child("ladybyte-file-api-test");
    REQUIRE(root);
    auto cleanup = root->remove();
    (void)cleanup;
    auto createdRoot = root->createDirectories();
    if (!createdRoot) FAIL(createdRoot.error().message);
    REQUIRE(createdRoot);

    auto source = root->child("source.txt");
    auto copied = root->child("copy.txt");
    auto moved = root->child("moved.txt");
    REQUIRE(source);
    REQUIRE(copied);
    REQUIRE(moved);
    REQUIRE(source->writeText("file abstraction"));
    auto text = source->readText();
    REQUIRE(text);
    CHECK(*text == "file abstraction");
    auto metadata = source->info();
    REQUIRE(metadata);
    CHECK_FALSE(metadata->directory);
    CHECK(metadata->size == 16);

    auto entries = root->list();
    REQUIRE(entries);
    CHECK(entries->size() == 1);
    REQUIRE(source->copyTo(*copied));
    CHECK(copied->readText().value() == "file abstraction");
    REQUIRE(copied->moveTo(*moved));
    CHECK_FALSE(copied->exists().value());
    CHECK(moved->exists().value());
    REQUIRE(source->remove());
    REQUIRE(moved->remove());
    REQUIRE(root->remove());
    CHECK_FALSE(root->exists().value());
  }

}  // namespace ladybyte::platform::files
