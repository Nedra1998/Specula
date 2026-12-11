/**
 * @file
 * @brief `InternCache`, a thread-safe cache that stores one canonical copy of each value.
 *
 * Interning lets equal values share
 * one immutable object, so they can be compared and hashed by pointer.
 */

#ifndef SPECULA_UTIL_CONTAINERS_INTERN_CACHE_HPP
#define SPECULA_UTIL_CONTAINERS_INTERN_CACHE_HPP

// IWYU pragma: private, include "specula/util/containers.hpp"

#include <functional>
#include <shared_mutex>

#include <tracy/Tracy.hpp>

#include "specula/types.hpp"
#include "specula/util/pstd.hpp"

namespace specula {
  /**
   * @brief Thread-safe intern table mapping each distinct value to one canonical `const T *`.
   *
   * The table is an open-addressing array of `const T *` (`nullptr` marks a free slot) probed
   * with triangular steps: offsets @f$ h, h+1, h+3, h+6, \ldots @f$ modulo the table size, which
   * starts at 256 and only ever doubles, so the probe visits every slot. Before inserting a new
   * value the table doubles and rehashes when @f$ 4 \cdot \mathit{size} > \mathit{capacity} @f$
   * (load factor above 1/4). There is no erase.
   *
   * **Ownership and lifetime.** Interned objects are created through an allocator backed by a
   * `pstd::pmr::monotonic_buffer_resource` owned by the cache (upstream: the constructor's
   * allocator). Returned pointers stay valid until the cache is destroyed, at which point the
   * arena is released wholesale.
   *
   * **Thread safety.** `lookup` is safe to call concurrently. It probes under a shared lock; on a
   * miss it drops that lock, takes the exclusive lock, re-probes (another thread may have
   * inserted the value meanwhile), then grows, creates and inserts under the exclusive lock. The
   * mutex is wrapped with Tracy's `TracySharedLockable` so contention shows up in the profiler.
   *
   * @warning Destructors of interned objects are never run: the arena releases its memory
   * without destroying them. A `T` that owns resources outside the arena (e.g. a heap-allocated
   * `std::string` buffer) leaks them.
   *
   * @tparam T Interned value type; must be equality-comparable with `==`.
   * @tparam Hash Default-constructible hash functor for `T`; constructed afresh for every hash.
   */
  template <typename T, typename Hash = std::hash<T>> class InternCache {
  public:
    /**
     * @brief Constructs an empty cache with 256 slots.
     * @param alloc Allocator for the slot table and upstream of the arena that holds interned
     * objects; defaults to the default memory resource.
     */
    InternCache(Allocator alloc = {})
        : hash_table(256, alloc), buffer_resource(alloc.resource()), item_alloc(&buffer_resource) {}

    /**
     * @brief Returns the canonical object equal to `item`, creating it with `create` if absent.
     * @warning `create` runs while the exclusive lock is held: it must not call back into this
     * cache (deadlock), and the object it returns must compare equal to and hash like `item`,
     * otherwise later lookups will not find it.
     *
     * @tparam F Callable as `T *(Allocator alloc, const T &item)`.
     * @param item Value to look up; only read, never stored.
     * @param create Factory called at most once, only on a miss, with the cache's arena allocator
     * and `item`. Objects it allocates from that allocator are owned by the cache.
     * @return Pointer to the interned object; stable until the cache is destroyed.
     */
    template <typename F> const T *lookup(const T &item, F create) {
      auto hashed_item = Hash()(item);
      size_t offset = hashed_item % hash_table.size();
      int step = 1;
      mutex.lock_shared();

      while (true) {
        if (!hash_table[offset]) {
          mutex.unlock_shared();
          mutex.lock();

          size_t offset = Hash()(item) % hash_table.size();
          int step = 1;
          while (true) {
            if (!hash_table[offset]) {
              break;
            } else if (*hash_table[offset] == item) {
              const T *ret = hash_table[offset];
              mutex.unlock();
              return ret;
            } else {
              offset += step;
              ++step;
              offset %= hash_table.size();
            }
          }

          if (4 * n_entries > hash_table.size()) {
            pstd::vector<const T *> new_hash(2 * hash_table.size(), hash_table.get_allocator());
            for (const T *ptr : hash_table) {
              if (ptr) {
                insert(ptr, &new_hash);
              }
            }
            hash_table.swap(new_hash);
          }

          ++n_entries;
          T *new_ptr = create(item_alloc, item);
          insert(new_ptr, &hash_table);
          mutex.unlock();
          return new_ptr;
        } else if (*hash_table[offset] == item) {
          const T *ret = hash_table[offset];
          mutex.unlock_shared();
          return ret;
        } else {
          offset += step;
          ++step;
          offset %= hash_table.size();
        }
      }
    }

    /**
     * @brief Returns the canonical object equal to `item`, copy-constructing it into the arena if
     * absent.
     * @param item Value to look up; copied on a miss.
     * @return Pointer to the interned object; stable until the cache is destroyed.
     */
    const T *lookup(const T &item) {
      return lookup(item, [](Allocator alloc, const T &item) { return alloc.new_object<T>(item); });
    }

    /**
     * @brief Returns the number of interned objects.
     * @note Reads without taking the lock, so it races with a concurrent `lookup`.
     *
     * @return Number of distinct values interned.
     */
    [[nodiscard]] size_t size() const { return n_entries; }
    /**
     * @brief Returns the number of table slots.
     * @note Reads without taking the lock, so it races with a concurrent `lookup`.
     *
     * @return Table size (256 times a power of two).
     */
    [[nodiscard]] size_t capacity() const { return hash_table.size(); }

  private:
    void insert(const T *ptr, pstd::vector<const T *> *table) {
      size_t offset = Hash()(*ptr) % table->size();
      int step = 1;
      while ((*table)[offset]) {
        offset += step;
        ++step;
        offset %= table->size();
      }

      (*table)[offset] = ptr;
    }

    pstd::pmr::monotonic_buffer_resource buffer_resource;
    Allocator item_alloc;
    size_t n_entries = 0;
    pstd::vector<const T *> hash_table;
    TracySharedLockable(std::shared_mutex, mutex);
  };
} // namespace specula

#endif // SPECULA_UTIL_CONTAINERS_INTERN_CACHE_HPP
