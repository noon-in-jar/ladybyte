#include <ladybyte/core/utility.h>

#include <memory>
#include <stdexcept>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte::core;

TEST_CASE("UUIDs parse and format canonical hexadecimal identifiers") {
	const auto nil = Uuid::nil();
	REQUIRE(nil.isNil());
	REQUIRE(Uuid::parse("00000000-0000-0000-0000-000000000000") == nil);
	const auto parsed = Uuid::parse("00112233-4455-6677-8899-AABBCCDDEEFF");
	REQUIRE(parsed);
	REQUIRE(parsed->toString() == "00112233-4455-6677-8899-aabbccddeeff");
	REQUIRE(parsed->bytes().front() == Byte{});
	REQUIRE(parsed->bytes().back() == Byte{0xff});
	REQUIRE(Uuid::parse("00112233-4455-6677-8899/aabbccddeeff").error() == Error::InvalidArgument);
	REQUIRE_FALSE(Uuid::parse("00112233-4455-6677-8899-aabbccddeefg"));
	REQUIRE_FALSE(Uuid::parse("00112233445566778899aabbccddeeff"));

	const auto generated = Uuid::generate();
	REQUIRE(generated);
	REQUIRE_FALSE(generated->isNil());
	REQUIRE((generated->bytes()[6] & Byte{0xf0}) == Byte{0x40});
	REQUIRE((generated->bytes()[8] & Byte{0xc0}) == Byte{0x80});
	REQUIRE(Uuid::parse(generated->toString()) == generated);
}

TEST_CASE("Handle maps invalidate reused generations and keep addresses stable") {
	struct Value {
		explicit Value(int number)
		    : number(number) {
			if (number < 0) {
				throw std::runtime_error("construction");
			}
		}

		int number;
	};

	std::pmr::unsynchronized_pool_resource resource;
	HandleMap<Value> values(&resource);
	REQUIRE_FALSE(Handle<Value>{}.valid());
	REQUIRE_THROWS_AS(values.create(-1), std::runtime_error);
	REQUIRE(values.size() == 0);

	const auto first = values.create(4);
	const auto* address = std::as_const(values).get(first);
	const auto erased = values.create(5);
	REQUIRE(values.erase(erased));
	REQUIRE_FALSE(values.erase(erased));
	REQUIRE_THROWS_AS(values.create(-1), std::runtime_error);
	const auto replacement = values.create(6);
	REQUIRE(replacement.index == erased.index);
	REQUIRE(replacement.generation == erased.generation + 1);
	REQUIRE_FALSE(values.contains(erased));
	REQUIRE(values.get(replacement)->number == 6);

	for (int i = 0; i < 32; ++i) {
		values.create(i);
	}
	REQUIRE(values.get(first) == address);
	values.clear();
	REQUIRE(values.size() == 0);

	for (int i = 0; i < 34; ++i) {
		values.create(i);
	}
	REQUIRE_FALSE(values.contains(first));
	REQUIRE_FALSE(values.contains(replacement));
}

TEST_CASE("Stable hashes use FNV-1a over the specified byte order") {
	STATIC_REQUIRE(hashString("") == 0xcbf29ce484222325ull);
	STATIC_REQUIRE(hashString("hello") == 0xa430d84680aabd0bull);
	constexpr std::array bytes{Byte{0x61}, Byte{}, Byte{0xff}};
	STATIC_REQUIRE(hashBytes(bytes) == hashString({"a\0\xff", 3}));
	constexpr std::array littleEndian{Byte{0x02},
	                                  Byte{0x01},
	                                  Byte{},
	                                  Byte{},
	                                  Byte{},
	                                  Byte{},
	                                  Byte{},
	                                  Byte{},
	                                  Byte{0x04},
	                                  Byte{0x03},
	                                  Byte{},
	                                  Byte{},
	                                  Byte{},
	                                  Byte{},
	                                  Byte{},
	                                  Byte{}};
	STATIC_REQUIRE(hashCombine(0x0102, 0x0304) == hashBytes(littleEndian));
}

TEST_CASE("ScopeExit runs cleanup on exception and supports release") {
	int calls = 0;
	try {
		auto cleanup = ScopeExit([value = std::make_unique<int>(2), &calls] {
			calls += *value;
		});
		throw std::runtime_error("failure");
	} catch (const std::runtime_error&) {
	}
	REQUIRE(calls == 2);
	{
		auto cleanup = ScopeExit([&] {
			++calls;
		});
		cleanup.release();
	}
	REQUIRE(calls == 2);
}
