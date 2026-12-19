#include <ladybyte/core.h>

#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ladybyte::core {
  namespace {
    struct Input : Event {};

    struct Key final : Input {
        explicit Key(int value)
          : code(value) {
        }

        int code;
    };

    struct Tick final : Event {};

    struct Recorder final : EventListener {
        void onEvent(const Event& event) override {
          received.push_back(&event);
        }

        std::vector<const Event*> received;
    };
  }  // namespace

  TEST_CASE("Runtime dispatch matches base and derived listeners in subscription order") {
    EventDispatcher dispatcher;
    Recorder all;
    Recorder input;
    auto first = dispatcher.subscribe(all);
    auto second = dispatcher.subscribe<Input>(input);
    std::vector<int> order;
    auto base = dispatcher.subscribe<Input>([&](const Input&) {
      order.push_back(1);
    });
    auto key = dispatcher.subscribe<Key>([&](const Key& event) {
      order.push_back(event.code);
    });
    auto last = dispatcher.subscribe([&](const Event&) {
      order.push_back(3);
    });

    Key pressed(2);
    const Event& event = pressed;
    dispatcher.publish(event);
    Tick tick;
    dispatcher.publish(tick);
    CHECK(all.received == std::vector<const Event*>{&pressed, &tick});
    CHECK(input.received == std::vector<const Event*>{&pressed});
    CHECK(order == std::vector<int>{1, 2, 3, 3});
  }

  TEST_CASE("Connection lifetime controls delivery and releases captured resources") {
    EventBus bus;
    auto empty = bus.subscribe<Tick>({});
    CHECK_FALSE(empty.isConnected());
    int calls = 0;
    auto resource = std::make_shared<int>(1);
    std::weak_ptr<int> observed = resource;
    {
      auto original = bus.subscribe<Tick>([&, resource](const Tick&) {
        calls += *resource;
      });
      resource.reset();
      auto moved = std::move(original);
      CHECK_FALSE(original.isConnected());
      CHECK(moved.isConnected());
      auto replaced = bus.subscribe<Tick>([&](const Tick&) {
        calls += 10;
      });
      replaced = std::move(moved);
      CHECK_FALSE(moved.isConnected());
      bus.publish(Tick{});
      CHECK(calls == 1);
    }
    CHECK(observed.expired());
    bus.publish(Tick{});
    CHECK(calls == 1);
  }

  TEST_CASE("Connections safely outlive their bus") {
    EventConnection connection;
    {
      EventBus bus;
      connection = bus.subscribe<Tick>([](const Tick&) {
      });
      REQUIRE(connection.isConnected());
    }
    CHECK_FALSE(connection.isConnected());
    connection.disconnect();
    connection.disconnect();
  }

  TEST_CASE("Disconnect takes effect immediately and new subscriptions see nested publications") {
    EventBus bus;
    EventConnection current, later, added;
    std::vector<int> calls;
    current = bus.subscribe<Key>([&](const Key& key) {
      current.disconnect();
      later.disconnect();
      added = bus.subscribe<Key>([&](const Key& nested) {
        calls.push_back(nested.code);
      });
      bus.publish(Key(2));
      calls.push_back(key.code);
    });
    later = bus.subscribe<Key>([&](const Key&) {
      calls.push_back(99);
    });
    bus.publish(Key(1));
    CHECK(calls == std::vector<int>{2, 1});
    bus.publish(Key(3));
    CHECK(calls == std::vector<int>{2, 1, 3});
  }

  TEST_CASE("Queued events retain ownership, dynamic type and FIFO order") {
    EventBus bus;
    Key local(1);
    bus.post(local);
    local.code = 90;
    bus.post(Tick{});
    std::unique_ptr<Event> owned = std::make_unique<Key>(2);
    bus.post(std::move(owned));
    bus.post(nullptr);
    std::vector<int> calls;
    auto key = bus.subscribe<Key>([&](const Key& e) {
      calls.push_back(e.code);
    });
    auto tick = bus.subscribe<Tick>([&](const Tick&) {
      calls.push_back(0);
    });
    CHECK(calls.empty());
    bus.dispatch();
    bus.dispatch();
    CHECK(calls == std::vector<int>{1, 0, 2});
  }

  TEST_CASE("Posting a base reference rejects slicing and leaves the queue unchanged") {
    EventBus bus;
    Key pressed(7);
    const Input& base = pressed;
    int calls = 0;
    auto connection = bus.subscribe<Input>([&](const Input&) {
      ++calls;
    });
    REQUIRE_THROWS_AS(bus.post(base), std::invalid_argument);
    bus.dispatch();
    CHECK(calls == 0);
    bus.post<Key>(pressed);
    bus.dispatch();
    CHECK(calls == 1);
  }

  TEST_CASE("Move-only payloads live until delivery or bus destruction") {
    struct Payload final : Event {
        std::unique_ptr<int> number = std::make_unique<int>(42);
        std::shared_ptr<int> token = std::make_shared<int>();
    };

    Payload payload;
    std::weak_ptr<int> token = payload.token;
    {
      EventBus bus;
      bus.post(std::move(payload));
      REQUIRE_FALSE(token.expired());
      SECTION("delivery") {
        int value = 0;
        auto connection = bus.subscribe<Payload>([&](const Payload& event) {
          value = *event.number;
        });
        bus.dispatch();
        CHECK(value == 42);
        CHECK(token.expired());
      }
      SECTION("bus destruction without dispatch") {
        CHECK_FALSE(token.expired());
      }
    }
    CHECK(token.expired());
  }

  TEST_CASE("Posts during dispatch wait until the next batch even with recursive dispatch") {
    EventBus bus;
    std::vector<int> calls;
    auto connection = bus.subscribe<Key>([&](const Key& event) {
      calls.push_back(event.code);
      if (event.code == 1) {
        bus.post(Key(3));
        bus.dispatch();
      }
    });
    bus.post(Key(1));
    bus.post(Key(2));
    bus.dispatch();
    CHECK(calls == std::vector<int>{1, 2});
    bus.dispatch();
    CHECK(calls == std::vector<int>{1, 2, 3});
  }

  TEST_CASE("A throwing listener leaves unprocessed events available for the next dispatch") {
    EventBus bus;
    std::vector<int> calls;
    auto connection = bus.subscribe<Key>([&](const Key& event) {
      calls.push_back(event.code);
      if (event.code == 1) {
        throw std::runtime_error("listener failed");
      }
    });
    bus.post(Key(1));
    bus.post(Key(2));
    REQUIRE_THROWS_AS(bus.dispatch(), std::runtime_error);
    bus.dispatch();
    CHECK(calls == std::vector<int>{1, 2});
  }
}  // namespace ladybyte::core
