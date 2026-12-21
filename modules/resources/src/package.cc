#include <algorithm>
#include <array>
#include <cstring>
#include <zstd.h>

#include "internal.h"

namespace ladybyte::resources {
  uint32_t checksum(View bytes) {
    static constexpr auto table = [] {
      std::array<uint32_t, 256> result{};
      for (unsigned i = 0; i < 256; ++i) {
        auto n = i;
        for (int j = 0; j < 8; ++j) {
          n = (n >> 1) ^ ((n & 1) ? 0xedb88320u : 0);
        }
        result[i] = n;
      }
      return result;
    }();
    uint32_t value = ~0u;
    for (auto b : bytes) {
      value = (value >> 8) ^ table[(value ^ unsigned(b)) & 255];
    }
    return ~value;
  }

  namespace {
    constexpr uint64_t header = 32, maxIndex = 64 << 20, maxChunk = 16 << 20;

    void put(Bytes& out, uint64_t n, unsigned count = 8) {
      while (count--) {
        out.push_back(std::byte(n & 255));
        n >>= 8;
      }
    }

    struct Cursor {
        View bytes;

        View take(size_t n) {
          check(n <= bytes.size(), "Truncated index");
          auto data = bytes.first(n);
          bytes = bytes.subspan(n);
          return data;
        }

        uint64_t get(unsigned n = 8) {
          uint64_t v = 0;
          unsigned shift = 0;
          for (auto b : take(n)) {
            v |= uint64_t(b) << shift;
            shift += 8;
          }
          return v;
        }
    };
  }  // namespace

  Bytes compress(View input, Compression method, int level) {
    check(input.size() <= maxChunk, "Chunk too large");
    if (method == Compression::None) {
      return {input.begin(), input.end()};
    }
    check(method == Compression::Zstd && level >= ZSTD_minCLevel() && level <= ZSTD_maxCLevel(),
      "Invalid compression settings");
    Bytes output(ZSTD_compressBound(input.size()));
    auto size = ZSTD_compress(output.data(), output.size(), input.data(), input.size(), level);
    check(!ZSTD_isError(size), "Zstd compression failed");
    output.resize(size);
    return output;
  }

  Bytes decompress(View input, Compression method, uint64_t size) {
    check(size <= maxChunk, "Chunk too large");
    if (method == Compression::None) {
      check(input.size() == size, "Invalid stored chunk");
      return {input.begin(), input.end()};
    }
    check(method == Compression::Zstd && input.size() <= ZSTD_compressBound(size),
      "Invalid compressed chunk");
    Bytes raw(size);
    check(ZSTD_findFrameCompressedSize(input.data(), input.size()) == input.size()
        && ZSTD_decompress(raw.data(), raw.size(), input.data(), input.size()) == size,
      "Invalid Zstd frame");
    return raw;
  }

  namespace {
    struct Chunk {
        uint64_t offset, stored, size;
        uint32_t crc;
    };

    struct Entry final : ResourceStream {
        Stream source;
        ResourceMetadata info;
        Compression method;
        std::vector<Chunk> chunks;

        ResourceMetadata metadata() const override {
          return info;
        }

        View mapped() const override {
          if (method != Compression::None || chunks.empty()) {
            return {};
          }
          auto bytes = source->mapped();
          if (bytes.empty()) {
            return {};
          }
          check(bytes.size() == source->metadata().size, "Invalid mapped source length");
          for (auto c : chunks) {
            check(checksum(bytes.subspan(c.offset, c.size)) == c.crc, "Mapped checksum mismatch");
          }
          return bytes.subspan(chunks.front().offset, info.size);
        }

        size_t readAt(uint64_t offset, std::span<std::byte> dst) const override {
          if (offset >= info.size || dst.empty()) {
            return 0;
          }
          size_t done = 0;
          for (auto c : chunks) {
            if (offset >= c.size) {
              offset -= c.size;
              continue;
            }
            Bytes block(c.stored);
            check(source->readAt(c.offset, block) == c.stored, "Truncated payload");
            if (method == Compression::Zstd) {
              block = decompress(block, method, c.size);
            }
            check(checksum(block) == c.crc, "Chunk checksum mismatch");
            auto n = std::min(dst.size(), block.size() - size_t(offset));
            std::copy_n(block.begin() + offset, n, dst.begin());
            done += n;
            dst = dst.subspan(n);
            offset = 0;
            if (dst.empty()) {
              break;
            }
          }
          return done;
        }
    };
  }  // namespace

  Bytes pack(const std::map<std::string, PackageEntry>& entries) {
    Bytes payload(header), index;
    check(entries.size() <= 100000, "Too many entries");
    for (auto& [key, entry] : entries) {
      check(keyOf(key) == key && entry.source && uint8_t(entry.compression) <= 1 && entry.chunkSize
          && entry.chunkSize <= maxChunk,
        "Invalid entry: " + key);
      auto n = entry.source->metadata().size;
      auto count = n / entry.chunkSize + (n % entry.chunkSize != 0);
      check(count <= maxIndex / 28 && index.size() + key.size() + 19 + 28 * count <= maxIndex,
        "Index too large");
      put(index, key.size(), 2);
      auto path = std::as_bytes(std::span(key));
      index.insert(index.end(), path.begin(), path.end());
      put(index, checksum(path), 4);
      put(index, uint8_t(entry.compression), 1);
      put(index, n);
      put(index, count, 4);
      for (uint64_t offset = 0; offset < n;) {
        Bytes data(std::min<uint64_t>(entry.chunkSize, n - offset));
        check(entry.source->readAt(offset, data) == data.size(), "Source changed");
        auto block = compress(data, entry.compression, entry.level);
        put(index, payload.size());
        put(index, block.size());
        put(index, data.size());
        put(index, checksum(data), 4);
        payload.insert(payload.end(), block.begin(), block.end());
        offset += data.size();
      }
    }
    Bytes fields;
    put(fields, 0x0050424c, 4);
    put(fields, 1, 2);
    put(fields, 0, 2);
    put(fields, entries.size(), 4);
    put(fields, payload.size());
    put(fields, index.size());
    put(fields, checksum(index), 4);
    std::copy(fields.begin(), fields.end(), payload.begin());
    payload.insert(payload.end(), index.begin(), index.end());
    return payload;
  }

  PackageMount::PackageMount(const std::filesystem::path& path) {
    parse(disk(path));
  }

  PackageMount::PackageMount(ResourceHandle<Bytes> bytes) {
    parse(memory(bytes));
  }

  PackageMount::PackageMount(Stream source) {
    parse(source);
  }

  void PackageMount::parse(Stream source) {
    std::array<std::byte, header> fields{};
    check(source && source->readAt(0, fields) == header, "Missing LBP header");
    Cursor h{fields};
    check(h.get(4) == 0x0050424c && h.get(2) == 1 && h.get(2) == 0,
      "Invalid LBP magic, version or flags");
    auto count = h.get(4), end = h.get(), size = h.get(), crc = h.get(4),
         total = source->metadata().size;
    check(count <= 100000 && end >= header && end <= total && size == total - end
        && size <= maxIndex,
      "Invalid LBP bounds");
    Bytes index(size);
    check(source->readAt(end, index) == size && checksum(index) == crc, "Invalid LBP index");
    Cursor r{index};
    uint64_t offset = header;
    while (count--) {
      auto name = r.take(r.get(2));
      std::string key(reinterpret_cast<const char*>(name.data()), name.size());
      check(keyOf(key) == key && r.get(4) == checksum(name) && !data_.contains(key),
        "Invalid LBP key");
      auto entry = std::make_shared<Entry>();
      entry->source = source;
      auto method = r.get(1);
      check(method <= 1, "Unsupported codec");
      entry->method = Compression(method);
      auto remaining = r.get();
      entry->info = {remaining, crc};
      auto chunks = r.get(4);
      check(chunks <= r.bytes.size() / 28, "Invalid chunk count");
      while (chunks--) {
        Chunk c{r.get(), r.get(), r.get(), uint32_t(r.get(4))};
        check(c.offset == offset && c.size && c.size <= remaining && c.size <= maxChunk && c.stored
            && c.stored <= end - offset
            && (method ? c.stored <= ZSTD_compressBound(c.size) : c.stored == c.size),
          "Invalid chunk bounds");
        remaining -= c.size;
        offset += c.stored;
        entry->chunks.push_back(c);
      }
      check(!remaining, "Missing chunks");
      data_.emplace(key, entry);
    }
    check(offset == end && r.bytes.empty(), "Trailing package data");
  }

  Stream PackageMount::open(std::string key) const {
    auto it = data_.find(keyOf(key));
    return it == data_.end() ? nullptr : it->second;
  }

  std::vector<std::string> PackageMount::files() const {
    std::vector<std::string> result;
    for (auto& [key, v] : data_) {
      result.push_back(key);
    }
    return result;
  }
}  // namespace ladybyte::resources
