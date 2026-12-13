/// @file
/// @brief Allocator-aware owners, borrowed views and generational resources.
#pragma once
#include <atomic>
#include <ladybyte/core/memory/allocator.h>
#include <memory>
#include <span>
#include <utility>
#include <vector>
namespace ladybyte::core::memory {
	/// @brief Mutable byte span that borrows storage until its owner
	/// invalidates it.
	using View = std::span<std::byte>;
	/// @brief Read-only byte span with no ownership of its backing storage.
	using ConstView = std::span<const std::byte>;
	/// @brief Owning PMR byte vector. Reallocation invalidates borrowed views.
	using Buffer = std::pmr::vector<std::byte>;
	/// @brief Weak observer of a shared value. Keep the allocator alive through
	/// the last observer.
	/// @tparam T Managed object type.
	template<class T>
	using Weak = std::weak_ptr<T>;
	/// @brief Deleter that destroys an object and returns storage to its
	/// allocator.
	/// @tparam T Managed object type.
	template<class T>
	struct Destroy {
		/// @brief Borrowed allocator that must remain valid through object
		/// destruction.
		Allocator *owner;
		/// @brief Destroy and deallocate one object.
		/// @param[in] object Non-null live object allocated through owner.
		void operator()(T *object) const noexcept {
			std::pmr::polymorphic_allocator<T>(owner).delete_object(object);
		}
	};
	/// @brief Exclusive owner with a borrowed allocator in its deleter.
	/// @tparam T Managed object type.
	template<class T>
	using Unique = std::unique_ptr<T, Destroy<T>>;
	/// @brief Construct a value with exclusive ownership.
	/// @tparam T Value type to construct.
	/// @tparam Args Forwarded constructor argument types.
	/// @param[in] owner Allocator that must outlive the resulting owner.
	/// @param[in] args Arguments forwarded to the value constructor.
	/// @return An exclusive owner.
	/// @throws std::bad_alloc If storage is unavailable. Constructor exceptions
	/// propagate.
	template<class T, class... Args>
	Unique<T> makeUnique(Allocator &owner, Args &&...args) {
		auto p = std::pmr::polymorphic_allocator<>(&owner).new_object<T>(
			std::forward<Args>(args)...);
		return Unique<T>(p, Destroy<T>{&owner});
	}
	/// @brief Construct a value with shared ownership.
	/// @tparam T Value type to construct.
	/// @tparam Args Forwarded constructor argument types.
	/// @param[in] owner Allocator that must outlive the resulting strong and
	/// weak references.
	/// @param[in] args Arguments forwarded to the value constructor.
	/// @return A shared owner whose control block uses the same allocator.
	/// @throws std::bad_alloc If storage is unavailable. Constructor exceptions
	/// propagate.
	template<class T, class... Args>
	std::shared_ptr<T> makeShared(Allocator &owner, Args &&...args) {
		return std::allocate_shared<T>(
			std::pmr::polymorphic_allocator<T>(&owner),
			std::forward<Args>(args)...);
	}

	/// @brief Shared node containing a value and an atomic strong count.
	/// @tparam T Managed object type.
	/// @note Distinct handles share an atomic count. Synchronize value access
	/// separately. The allocator must allow release on the final owner’s
	/// thread.
	template<class T>
	class Intrusive {
		/// @cond INTERNAL
		struct Node {
			std::atomic<Size> references{1};
			Allocator		 &owner;
			T				  value;
			template<class... Args>
			Node(Allocator &a, Args &&...args) :
				owner(a), value(std::forward<Args>(args)...) {
			}
		};
		/// @endcond
		Node *node{};

	  public:
		/// @brief Create an empty handle.
		Intrusive() = default;
		/// @brief Construct a value and its counter in one allocation.
		/// @tparam Args Forwarded constructor argument types.
		/// @param[in] owner Allocator borrowed through the last release.
		/// @param[in] args Arguments forwarded to the value constructor.
		template<class... Args>
		explicit Intrusive(Allocator &owner, Args &&...args) :
			node(makeUnique<Node>(owner, owner, std::forward<Args>(args)...)
					 .release()) {
		}
		/// @brief Acquire another strong reference.
		/// @param[in] other Handle to share, possibly empty.
		Intrusive(const Intrusive &other) noexcept : node(other.node) {
			if (node)
				node->references.fetch_add(1, std::memory_order_relaxed);
		}
		/// @brief Transfer ownership and leave the source empty.
		/// @param[in,out] other Source handle.
		Intrusive(Intrusive &&other) noexcept :
			node(std::exchange(other.node, nullptr)) {
		}
		/// @brief Replace the current reference using copy or move assignment.
		/// @param[in] other Replacement reference.
		/// @return This handle after assignment.
		Intrusive &operator=(Intrusive other) noexcept {
			std::swap(node, other.node);
			return *this;
		}
		/// @brief Drop one reference and destroy the node on the final release.
		~Intrusive() {
			if (node &&
				node->references.fetch_sub(1, std::memory_order_acq_rel) == 1)
				Destroy<Node>{&node->owner}(node);
		}
		/// @brief Inspect the shared value.
		/// @return A pointer borrowed until the final release, or null for an
		/// empty handle.
		T *get() const noexcept {
			return node ? &node->value : nullptr;
		}
	};
	/// @brief Scoped raw block released through its original allocator.
	/// @note With a stack allocator, destroy scopes in reverse allocation
	/// order.
	class Temporary {
		Allocator &owner;
		Size	   size, alignment;
		void	  *pointer;

	  public:
		/// @brief Obtain uninitialized byte storage.
		/// @param[in] a Allocator borrowed for this scope.
		/// @param[in] n Requested byte count.
		/// @param[in] align Power-of-two alignment in bytes.
		/// @throws std::bad_alloc If allocation fails.
		Temporary(Allocator &a, Size n, Size align = DefaultAlignment) :
			owner(a), size(n), alignment(align), pointer(a.allocate(n, align)) {
		}
		/// @brief Copy construction is disabled to keep ownership exclusive.
		Temporary(const Temporary &) = delete;
		/// @brief Copy assignment is disabled to keep ownership exclusive.
		Temporary &operator=(const Temporary &) = delete;
		/// @brief Release the block without invoking user destructors.
		~Temporary() {
			owner.deallocate(pointer, size, alignment);
		}
		/// @brief Borrow the scoped block.
		/// @return A mutable span valid until destruction or allocator reset.
		View view() const {
			return {static_cast<std::byte *>(pointer), size};
		}
	};
	/// @brief Table owning individually allocated values and issuing
	/// generation-checked handles.
	/// @tparam T Managed object type.
	/// @note Synchronize accesses externally. Handles belong to the issuing
	/// table only.
	template<class T>
	class Resources {
		/// @cond INTERNAL
		struct Slot {
			std::uint64_t generation{1};
			Unique<T>	  value{nullptr, Destroy<T>{nullptr}};
		};
		/// @endcond
		Allocator			  &owner;
		std::pmr::vector<Slot> slots;

	  public:
		/// @brief Non-owning identifier scoped to the issuing table.
		struct Handle {
			/// @brief Slot position in the table.
			Size index;
			/// @brief Slot generation at creation. Erasure invalidates this
			/// generation.
			std::uint64_t generation;
		};
		/// @brief Create an empty table.
		/// @param[in] a Allocator borrowed by the table and all its objects.
		/// Must support arbitrary release order.
		explicit Resources(Allocator &a) : owner(a), slots(&a) {
		}
		/// @brief Copy construction is disabled to keep ownership exclusive.
		Resources(const Resources &) = delete;
		/// @brief Copy assignment is disabled to keep ownership exclusive.
		Resources &operator=(const Resources &) = delete;
		/// @brief Construct and register a new resource.
		/// @tparam Args Forwarded constructor argument types.
		/// @param[in] args Arguments forwarded to the value constructor.
		/// @return A handle valid until erasure or table destruction.
		template<class... Args>
		Handle create(Args &&...args) {
			auto value = makeUnique<T>(owner, std::forward<Args>(args)...);
			Size i	   = 0;
			while (i < slots.size() && (slots[i].value || !slots[i].generation))
				++i;
			if (i == slots.size())
				slots.emplace_back();
			slots[i].value = std::move(value);
			return {i, slots[i].generation};
		}
		/// @brief Look up a resource by generation.
		/// @param[in] h Handle from this table.
		/// @return A pointer borrowed until erasure or table destruction, or
		/// null for a stale or invalid slot.
		T *get(Handle h) const noexcept {
			return h.index < slots.size() &&
						   slots[h.index].generation == h.generation
					   ? slots[h.index].value.get()
					   : nullptr;
		}
		/// @brief Destroy one resource and invalidate its handle.
		/// @param[in] h Handle from this table.
		/// @return True if a live resource was removed.
		bool erase(Handle h) {
			if (!get(h))
				return false;
			auto &slot = slots[h.index];
			++slot.generation;
			slot.value.reset();
			return true;
		}
	};
} // namespace ladybyte::core::memory
