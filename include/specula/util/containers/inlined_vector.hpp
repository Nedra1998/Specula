/**
 * @file
 * @brief `InlinedVector`, a dynamic array with inline storage for its first `N` elements.
 *
 * A small-buffer-optimised vector for places where element counts are usually small (image channel
 * lists, vertex one-rings in Loop subdivision) so that the common case performs no heap allocation.
 *
 * @see https://en.cppreference.com/w/cpp/container/vector
 */

#ifndef SPECULA_UTIL_CONTAINERS_INLINED_VECTOR_HPP
#define SPECULA_UTIL_CONTAINERS_INLINED_VECTOR_HPP

// IWYU pragma: private, include "specula/util/containers.hpp"

#include <cstddef>
#include <initializer_list>
#include <iterator>

#include "specula/macros.hpp"
#include "specula/util/log.hpp"
#include "specula/util/pstd.hpp"

namespace specula {

  /**
   * @brief Contiguous dynamic array that stores up to `N` elements inline before spilling to the
   * heap.
   *
   * Storage layout: an uninitialised inline buffer `fixed[N]` (in an anonymous union, so its
   * elements are constructed and destroyed manually) and a heap pointer `ptr`, which doubles as
   * the discriminator. While `ptr == nullptr` the elements live in `fixed` and `capacity()` is
   * `N`. When `reserve()` (directly, or via growth in `push_back`, `insert`, `resize` or a
   * constructor) needs more room, it allocates exactly the requested capacity from `Allocator`,
   * move-constructs every element into it, destroys the originals and from then on uses the heap
   * buffer only. The vector never returns to inline storage, even after `clear()`. `push_back`
   * doubles the capacity when full. Iterators are raw pointers and are invalidated by any spill
   * or reallocation.
   *
   * Differences from `std::vector`:
   * - allocators are never propagated on copy/move assignment; the copy constructor uses a
   *   default-constructed allocator rather than `other.get_allocator()`;
   * - `insert` only supports appending at `end()`;
   * - no `at`, `emplace`, `emplace_back`, `shrink_to_fit`, `swap`, range `erase`, range or list
   *   `assign`, `resize(count, value)` or comparison operators;
   * - only the read-only accessors are `SPECULA_CPU_GPU`; anything that allocates, constructs or
   *   destroys is host-only.
   *
   * Differences from pbrt-v4: pbrt's `LOG_FATAL("TODO")` stubs (single-element `insert`,
   * `emplace`, `swap`, ...) are dropped; `insert(pos, init)` is implemented by forwarding to the
   * range overload; `resize` destroys the trailing elements correctly when shrinking (pbrt's loop
   * tests `n < size()`); the move constructor and move assignment are `noexcept`; the
   * allocator-extended move constructor has lost pbrt's `LOG_FATAL("TODO")` guard; and
   * `reserve` returns early only when `capacity() > n` (pbrt: `>=`).
   * @todo Because `reserve` reallocates when `capacity() == n`, filling a vector with exactly `N`
   * elements via a constructor or `assign` spills to the heap, and `reserve(capacity())` always
   * reallocates.
   *
   * @tparam T Element type.
   * @tparam N Number of elements stored inline before the first heap allocation.
   * @tparam Allocator Allocator providing heap storage and element construction/destruction
   * (also used for elements in the inline buffer); defaults to `pmr::polymorphic_allocator<T>`.
   * @see pstd::vector
   */
  template <typename T, size_t N, class Allocator = pstd::pmr::polymorphic_allocator<T>>
  class InlinedVector {
  public:
    /// @brief Element type.
    using value_type = T;
    /// @brief Allocator type.
    using allocator_type = Allocator;
    /// @brief Unsigned size/index type.
    using size_type = std::size_t;
    /// @brief Signed iterator difference type.
    using difference_type = std::ptrdiff_t;
    /// @brief Element reference.
    using reference = value_type &;
    /// @brief Const element reference.
    using const_reference = const value_type &;
    /// @brief Element pointer.
    using pointer = value_type *;
    /// @brief Const element pointer.
    using const_pointer = const value_type *;
    /// @brief Iterator; a raw element pointer.
    using iterator = value_type *;
    /// @brief Const iterator; a raw const element pointer.
    using const_iterator = const value_type *;
    /// @brief Reverse iterator.
    using reverse_iterator = std::reverse_iterator<iterator>;
    /// @brief Const reverse iterator.
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    /**
     * @brief Constructs an empty vector using the inline buffer (`capacity() == N`).
     * @param alloc Allocator used for any later heap storage.
     */
    InlinedVector(const Allocator &alloc = {}) : alloc(alloc) {}
    /**
     * @brief Constructs `count` copies of `value`.
     * @param count Number of elements; inline if `count < N`, otherwise heap-allocated.
     * @param value Value to copy into each element.
     * @param alloc Allocator used for the storage.
     */
    InlinedVector(size_t count, const T &value, const Allocator &alloc = {}) : alloc(alloc) {
      reserve(count);
      for (size_t i = 0; i < count; ++i) {
        this->alloc.template construct<T>(begin() + i, value);
      }
      n_stored = count;
    }
    /**
     * @brief Constructs `count` copies of a value-initialised `T{}`.
     * @note Unlike `std::vector`, this is not `explicit`, and elements are copy-constructed from a
     * single `T{}` rather than each being value-initialised in place.
     *
     * @param count Number of elements.
     * @param alloc Allocator used for the storage.
     */
    InlinedVector(size_t count, const Allocator &alloc = {}) : InlinedVector(count, T{}, alloc) {}
    /**
     * @brief Constructs a deep copy of `other` in storage from `alloc`.
     * @note `alloc` defaults to `Allocator{}`, not `other.get_allocator()` as in `std::vector`.
     *
     * @param other Vector to copy.
     * @param alloc Allocator used for the new storage.
     */
    InlinedVector(const InlinedVector &other, const Allocator &alloc = {}) : alloc(alloc) {
      reserve(other.size());
      for (size_t i = 0; i < other.size(); ++i) {
        this->alloc.template construct<T>(begin() + i, other[i]);
      }
      n_stored = other.size();
    }
    /**
     * @brief Copies the range `[first, last)`.
     * @warning Unconstrained, unlike `std::vector`: `InlinedVector<int, 4>(3, 5)` selects this
     * overload with `InputIt = int` instead of the `(count, value)` constructor, and then fails
     * to compile on `*iter`.
     *
     * @tparam InputIt Iterator type of the source range.
     * @param first Start of the source range.
     * @param last End (exclusive) of the source range.
     * @param alloc Allocator used for the storage.
     * @pre `last - first` must be valid, i.e. `InputIt` must in practice be random access.
     */
    template <typename InputIt>
    InlinedVector(InputIt first, InputIt last, const Allocator &alloc = {}) : alloc(alloc) {
      reserve(last - first);
      for (InputIt iter = first; iter != last; ++iter, ++n_stored) {
        this->alloc.template construct<T>(begin() + n_stored, *iter);
      }
    }
    /**
     * @brief Takes `other`'s heap buffer, or move-constructs its inline elements.
     *
     * Copies `other`'s allocator. If `other.size() <= N` the elements are move-constructed from
     * `other`'s inline buffer and `other.size()` is left unchanged, so that `other`'s destructor
     * runs the moved-from elements' destructors; otherwise the heap buffer is taken and `other`
     * is left empty.
     * @todo The inline/heap test is `other.n_stored <= N` rather than `other.ptr == nullptr`: a
     * heap-backed `other` holding at most `N` elements (e.g. after `pop_back`) has its
     * unconstructed inline buffer "moved" into this vector's inline buffer, and `other`, now
     * inline with a non-zero size, destroys unconstructed objects. UB for non-trivial `T`;
     * inherited from pbrt-v4.
     * @todo Unconditionally `noexcept` (pbrt's is not), even though `T`'s move constructor may
     * throw.
     *
     * @param other Vector to move from.
     */
    InlinedVector(InlinedVector &&other) noexcept
        : alloc(other.alloc), ptr(other.ptr), n_alloc(other.n_alloc), n_stored(other.n_stored) {

      if (other.n_stored <= N) {
        for (size_t i = 0; i < other.n_stored; ++i) {
          alloc.template construct<T>(fixed + i, std::move(other.fixed[i]));
        }
      } else {
        other.n_stored = 0;
      }
      other.n_alloc = 0;
      other.ptr = nullptr;
    }
    /**
     * @brief Takes `other`'s storage if `alloc == other.get_allocator()`, otherwise moves each
     * element into new storage.
     * @todo The parameter `alloc` shadows the member, which is never initialised from it and is
     * default-constructed; the unequal-allocator path therefore reserves with the member but
     * constructs with the parameter. Because the parameter is `const`, `alloc == other.alloc` and
     * `alloc.construct` do not compile with `pmr::polymorphic_allocator` (both are non-`const`
     * members), so this constructor is unusable with the default allocator. pbrt guards it with
     * `LOG_FATAL("TODO")`.
     * @todo In the equal-allocator, inline case, elements are move-*assigned* into this vector's
     * unconstructed inline buffer, and `other.size()` is reset to `0` so the moved-from elements
     * are never destroyed. UB for non-trivial `T`.
     *
     * @param other Vector to move from; left empty when the allocators compare equal.
     * @param alloc Allocator compared against `other`'s; not stored (see above).
     */
    InlinedVector(InlinedVector &&other, const Allocator alloc) {
      if (alloc == other.alloc) {
        ptr = other.ptr;
        n_alloc = other.n_alloc;
        n_stored = other.n_stored;
        if (other.n_stored <= N) {
          for (int i = 0; i < other.n_stored; ++i) {
            fixed[i] = std::move(other.fixed[i]);
          }
        }
        other.ptr = nullptr;
        other.n_alloc = other.n_stored = 0;
      } else {
        reserve(other.size());
        for (size_t i = 0; i < other.size(); ++i) {
          alloc.template construct<T>(begin() + i, std::move(other[i]));
        }
        n_stored = other.size();
      }
    }
    /**
     * @brief Copies the elements of `init`.
     * @param init Elements to copy.
     * @param alloc Allocator used for the storage.
     */
    InlinedVector(std::initializer_list<T> init, const Allocator &alloc = {})
        : InlinedVector(init.begin(), init.end(), alloc) {}

    /// @brief Destroys all elements and releases the heap buffer, if any.
    ~InlinedVector() {
      clear();
      alloc.deallocate_object(ptr, n_alloc);
    }

    /**
     * @brief Replaces the contents with a deep copy of `other`; keeps this vector's allocator.
     * @param other Vector to copy from.
     * @return Reference to `*this`.
     */
    InlinedVector &operator=(const InlinedVector &other) {
      if (this == &other) {
        return *this;
      }
      clear();
      reserve(other.size());
      for (size_t i = 0; i < other.size(); ++i) {
        alloc.template construct<T>(begin() + i, other[i]);
      }
      n_stored = other.size();
      return *this;
    }
    /**
     * @brief Swaps storage with `other` when the allocators compare equal, otherwise
     * move-constructs each element into this vector's storage.
     *
     * In the equal-allocator case this vector is cleared first and the pointers and counts are
     * swapped; if `other` was inline its elements are then move-constructed into this vector's
     * inline buffer and `other.size()` is restored so its destructor destroys the moved-from
     * elements.
     * @warning Marked `noexcept` although the unequal-allocator path allocates.
     * @todo If this vector was heap-backed and `other` inline, `other` receives this vector's old
     * (now empty) heap buffer together with the restored size, so its destructor destroys
     * unconstructed heap slots while the moved-from inline elements are never destroyed. UB for
     * non-trivial `T`; inherited from pbrt-v4.
     *
     * @param other Vector to move from.
     * @return Reference to `*this`.
     */
    InlinedVector &operator=(InlinedVector &&other) noexcept {
      if (this == &other) {
        return *this;
      }
      clear();

      if (alloc == other.alloc) {
        pstd::swap(ptr, other.ptr);
        pstd::swap(n_alloc, other.n_alloc);
        pstd::swap(n_stored, other.n_stored);
        if (n_stored > 0 && (ptr == nullptr)) {
          for (size_t i = 0; i < n_stored; ++i) {
            alloc.template construct<T>(fixed + i, std::move(other.fixed[i]));
          }
          other.n_stored = n_stored;
        }
      } else {
        reserve(other.size());
        for (size_t i = 0; i < other.size(); ++i) {
          alloc.template construct<T>(begin() + i, std::move(other[i]));
        }
        n_stored = other.size();
      }

      return *this;
    }

    /**
     * @brief Replaces the contents with copies of the elements of `init`.
     * @note Takes a non-`const` lvalue reference, so `v = {a, b}` cannot bind to it and instead
     * builds a temporary through the `initializer_list` constructor and move-assigns it.
     *
     * @param init Elements to copy.
     * @return Reference to `*this`.
     */
    InlinedVector &operator=(std::initializer_list<T> &init) {
      clear();
      reserve(init.size());
      for (const auto &value : init) {
        alloc.template construct<T>(begin() + n_stored, value);
        ++n_stored;
      }
      return *this;
    }

    /**
     * @brief Replaces the contents with `count` copies of `value`.
     * @param count Number of elements.
     * @param value Value to copy into each element.
     */
    void assign(size_type count, const T &value) {
      clear();
      reserve(count);
      for (size_t i = 0; i < count; ++i) {
        alloc.template construct<T>(begin() + i, value);
      }
      n_stored = count;
    }

    /**
     * @brief Returns an iterator to the first element.
     * @return Iterator to the first element.
     */
    SPECULA_CPU_GPU iterator begin() { return ptr ? ptr : fixed; }
    /**
     * @brief Returns an iterator to the first element.
     * @return Const iterator to the first element.
     */
    SPECULA_CPU_GPU const_iterator begin() const { return ptr ? ptr : fixed; }
    /**
     * @brief Returns a const iterator to the first element.
     * @return Const iterator to the first element.
     */
    SPECULA_CPU_GPU const_iterator cbegin() const { return ptr ? ptr : fixed; }

    /**
     * @brief Returns an iterator one past the last element.
     * @return Iterator one past the last element.
     */
    SPECULA_CPU_GPU iterator end() { return begin() + n_stored; }
    /**
     * @brief Returns an iterator one past the last element.
     * @return Const iterator one past the last element.
     */
    SPECULA_CPU_GPU const_iterator end() const { return begin() + n_stored; }
    /**
     * @brief Returns a const iterator one past the last element.
     * @return Const iterator one past the last element.
     */
    SPECULA_CPU_GPU const_iterator cend() const { return begin() + n_stored; }

    /**
     * @brief Returns a reverse iterator to the last element.
     * @return Reverse iterator to the last element.
     */
    SPECULA_CPU_GPU reverse_iterator rbegin() { return reverse_iterator(end()); }
    /**
     * @brief Returns a reverse iterator to the last element.
     * @return Const reverse iterator to the last element.
     */
    SPECULA_CPU_GPU const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }
    /**
     * @brief Returns a reverse iterator one before the first element.
     * @return Reverse iterator one before the first element.
     */
    SPECULA_CPU_GPU reverse_iterator rend() { return reverse_iterator(begin()); }
    /**
     * @brief Returns a reverse iterator one before the first element.
     * @return Const reverse iterator one before the first element.
     */
    SPECULA_CPU_GPU const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }

    /**
     * @brief Returns a copy of the allocator.
     * @return The allocator.
     */
    allocator_type get_allocator() const { return alloc; }

    /**
     * @brief Returns the number of constructed elements.
     * @return Number of elements.
     */
    SPECULA_CPU_GPU [[nodiscard]] size_t size() const { return n_stored; }
    /**
     * @brief Returns whether `size() == 0`.
     * @return `true` if the vector has no elements.
     */
    SPECULA_CPU_GPU [[nodiscard]] bool empty() const { return size() == 0; }
    /**
     * @brief Returns the largest representable size; not tied to the allocator.
     * @return `size_t(-1)`.
     */
    SPECULA_CPU_GPU [[nodiscard]] size_t max_size() const { return (size_t)-1; }
    /**
     * @brief Returns the storage capacity: `N` while inline, else the heap capacity.
     * @return Current capacity in elements.
     */
    SPECULA_CPU_GPU [[nodiscard]] size_t capacity() const { return ptr ? n_alloc : N; }

    /**
     * @brief Moves the elements into a heap buffer of exactly `n` elements unless
     * `capacity() > n`; never shrinks.
     *
     * Each element is move-constructed into the new buffer and the original destroyed, whether
     * it was in the inline buffer or a previous heap buffer (which is then freed).
     * @todo The early-out is `capacity() > n` (pbrt: `>=`), so `reserve(capacity())`
     * reallocates and requesting exactly `N` elements spills an inline vector to the heap.
     *
     * @param n Minimum capacity required.
     */
    void reserve(size_t n) {
      if (capacity() > n) {
        return;
      }

      T *ra = alloc.template allocate_object<T>(n);
      for (size_t i = 0; i < n_stored; ++i) {
        alloc.template construct<T>(ra + i, std::move(begin()[i]));
        alloc.destroy(begin() + i);
      }

      alloc.deallocate_object(ptr, n_alloc);
      n_alloc = n;
      ptr = ra;
    }

    /**
     * @brief Returns the element at `index`.
     * @param index Position of the element.
     * @return Reference to the element at `index`.
     * @pre `index < size()`; checked only with `DASSERT_LT`.
     */
    SPECULA_CPU_GPU reference operator[](size_type index) {
      DASSERT_LT(index, size());
      return begin()[index];
    }
    /**
     * @brief Returns the element at `index`.
     * @param index Position of the element.
     * @return Const reference to the element at `index`.
     * @pre `index < size()`; checked only with `DASSERT_LT`.
     */
    SPECULA_CPU_GPU const_reference operator[](size_type index) const {
      DASSERT_LT(index, size());
      return begin()[index];
    }

    /**
     * @brief Returns the first element.
     * @return Reference to the first element.
     * @pre `!empty()` (not checked).
     */
    SPECULA_CPU_GPU reference front() { return *begin(); }
    /**
     * @brief Returns the first element.
     * @return Const reference to the first element.
     * @pre `!empty()` (not checked).
     */
    SPECULA_CPU_GPU const_reference front() const { return *begin(); }
    /**
     * @brief Returns the last element.
     * @return Reference to the last element.
     * @pre `!empty()` (not checked).
     */
    SPECULA_CPU_GPU reference back() { return *(begin() + n_stored - 1); }
    /**
     * @brief Returns the last element.
     * @return Const reference to the last element.
     * @pre `!empty()` (not checked).
     */
    SPECULA_CPU_GPU const_reference back() const { return *(begin() + n_stored - 1); }
    /**
     * @brief Returns a pointer to the current storage (inline buffer or heap); never `nullptr`.
     * @return Pointer to the first element.
     */
    SPECULA_CPU_GPU pointer data() { return ptr ? ptr : fixed; }
    /**
     * @brief Returns a pointer to the current storage (inline buffer or heap); never `nullptr`.
     * @return Const pointer to the first element.
     */
    SPECULA_CPU_GPU const_pointer data() const { return ptr ? ptr : fixed; }

    /// @brief Destroys all elements; the storage (inline or heap) is kept.
    void clear() {
      for (size_t i = 0; i < n_stored; ++i) {
        alloc.destroy(begin() + i);
      }
      n_stored = 0;
    }

    /**
     * @brief Appends copies of `[first, last)`; only `pos == end()` is supported.
     * @todo Returns the new `end()`, not an iterator to the first inserted element as
     * `std::vector` does.
     * @todo For any other `pos` it only logs at critical level (which does not abort) and then
     * falls off the end of the function without returning: UB.
     *
     * @tparam InputIt Iterator type of the source range.
     * @param pos Insertion point; must equal `end()`.
     * @param first Start of the source range.
     * @param last End (exclusive) of the source range.
     * @return Iterator one past the last inserted element, i.e. the new `end()`.
     * @pre `pos == end()`, and `last - first` is valid (random-access `InputIt`).
     */
    template <typename InputIt> iterator insert(const_iterator pos, InputIt first, InputIt last) {
      if (pos == end()) {
        reserve(size() + (last - first));
        iterator pos = end();
        for (auto iter = first; iter != last; ++iter, ++pos) {
          alloc.template construct<T>(pos, *iter);
        }
        n_stored += last - first;
        return pos;
      } else {
        LOG_CRITICAL("InlinedVector does not support inserting into the vector, only to the end");
      }
    }

    /**
     * @brief Appends copies of the elements of `init`; forwards to the range overload.
     * @param pos Insertion point; must equal `end()`.
     * @param init Elements to copy.
     * @return Iterator one past the last inserted element, i.e. the new `end()`.
     * @pre `pos == end()`.
     */
    iterator insert(const_iterator pos, std::initializer_list<T> init) {
      return insert(pos, init.begin(), init.end());
    }

    /**
     * @brief Removes the element at `cpos`, shifting later elements down by move assignment.
     * @param cpos Position of the element to remove.
     * @return Iterator to the element that followed the removed one (same position as `cpos`).
     * @pre `cpos` is a dereferenceable iterator into this vector (not `end()`, vector not empty).
     */
    iterator erase(const_iterator cpos) {
      iterator pos = begin() + (cpos - begin());
      while (pos != end() - 1) {
        *pos = std::move(*(pos + 1));
        ++pos;
      }
      alloc.destroy(pos);
      --n_stored;
      return begin() + (cpos - begin());
    }

    /**
     * @brief Appends a copy of `value`, doubling the capacity first if the vector is full.
     * @warning `value` must not refer to an element of this vector: on growth the elements are
     * moved and destroyed before `value` is copied, leaving it dangling.
     *
     * @param value Value to copy.
     */
    void push_back(const T &value) {
      if (size() == capacity()) {
        reserve(2 * capacity());
      }
      alloc.construct(begin() + n_stored, value);
      ++n_stored;
    }

    /**
     * @brief Appends `value` by move, doubling the capacity first if the vector is full.
     * @warning `value` must not refer to an element of this vector (see the copying overload).
     *
     * @param value Value to move from.
     */
    void push_back(T &&value) {
      if (size() == capacity()) {
        reserve(2 * capacity());
      }
      alloc.construct(begin() + n_stored, std::move(value));
      ++n_stored;
    }

    /**
     * @brief Destroys the last element.
     * @pre `!empty()` (`DASSERT`ed in debug builds).
     */
    void pop_back() {
      DASSERT(!empty());
      alloc.destroy(begin() + n_stored - 1);
      --n_stored;
    }

    /**
     * @brief Resizes to `n` elements, destroying trailing ones or value-initialising new ones.
     * @param n New size; growth reserves exactly `n`.
     */
    void resize(size_type n) {
      if (n < size()) {
        for (size_t i = n; i < size(); ++i) {
          alloc.destroy(begin() + i);
        }
      } else if (n > size()) {
        reserve(n);
        for (size_t i = n_stored; i < n; ++i) {
          alloc.construct(begin() + i);
        }
      }
      n_stored = n;
    }

  private:
    Allocator alloc;
    T *ptr = nullptr;
    union {
      T fixed[N];
    };
    size_t n_alloc = 0, n_stored = 0;
  };
}; // namespace specula

#endif // SPECULA_UTIL_CONTAINERS_INLINED_VECTOR_HPP
