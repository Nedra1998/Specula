/**
 * @file
 * @brief `HashMap`, an insert-only open-addressing hash map.
 *
 * Its storage comes from a
 * `pmr::polymorphic_allocator` and its lookups are `SPECULA_CPU_GPU`, so a map built on the host
 * can be queried from device code.
 */

#ifndef SPECULA_UTIL_CONTAINERS_HASH_MAP_HPP
#define SPECULA_UTIL_CONTAINERS_HASH_MAP_HPP

// IWYU pragma: private, include "specula/util/containers.hpp"

#include "specula/macros.hpp"
#include "specula/util/check.hpp"
#include "specula/util/pstd.hpp"

namespace specula {
  /**
   * @brief Insert-only hash map with open addressing and quadratic probing.
   *
   * Entries live directly in a power-of-two table of `pstd::optional<std::pair<Key, Value>>`
   * slots; an empty optional marks a free slot. A key hashing to `h` probes the slots
   * @f$ (h + \lfloor n/2 \rfloor + \lfloor n^2/2 \rfloor) \bmod \mathit{capacity} @f$ for
   * @f$ n = 0, 1, 2, \ldots @f$ until it finds the key or an empty slot. The table starts with 8
   * slots and, when an insertion of a new key would make @f$ 3 \cdot \mathit{size} >
   * \mathit{capacity} @f$ (load factor above 1/3), grows to @f$ \max(64, 2 \cdot
   * \mathit{capacity}) @f$ slots and rehashes every entry. There is no erase.
   *
   * Growing invalidates all iterators, pointers and references into the map; inserting without
   * growing (including overwriting an existing key) leaves them valid. Only the lookup and
   * iteration members are `SPECULA_CPU_GPU`; `insert` and `clear` are host-only.
   *
   * Unlike pbrt-v4's `HashMap`, it is movable (defaulted move construction and assignment).
   *
   * @note `Hash` is default-constructed on every lookup, so stateful hashers are not supported,
   * and only its low bits select the slot (`hash & (capacity - 1)`).
   *
   * @tparam Key Key type; must be copyable and equality-comparable with `==`.
   * @tparam Value Mapped type; must be copyable.
   * @tparam Hash Default-constructible hash functor for `Key`.
   * @tparam Allocator Allocator type accepted by the constructor. The table itself is a
   * `pstd::vector<TableEntry>` with its default `pmr::polymorphic_allocator<TableEntry>`, so
   * `alloc` is converted to that and this parameter has no other effect.
   */
  template <typename Key, typename Value, typename Hash = std::hash<Key>,
            typename Allocator =
                pstd::pmr::polymorphic_allocator<pstd::optional<std::pair<Key, Value>>>>
  class HashMap {
  public:
    /// @brief Table slot: an entry, or empty when the slot is free.
    using TableEntry = pstd::optional<std::pair<Key, Value>>;

    /**
     * @brief Forward iterator over the occupied slots, in table order.
     *
     * Holds a pointer to the current slot and to the end of the table; only `HashMap` can
     * construct one. Iteration order is unspecified and changes when the table grows.
     */
    class Iterator {
    public:
      /**
       * @brief Advances to the next occupied slot, or to `end()`.
       * @return Reference to `*this`.
       */
      SPECULA_CPU_GPU Iterator &operator++() {
        while (++ptr < end && !ptr->has_value()) {
        }
        return *this;
      }
      /**
       * @brief Advances to the next occupied slot and returns the previous position.
       * @param postfix Postfix-increment tag (ignored).
       * @return Copy of the iterator before advancing.
       */
      SPECULA_CPU_GPU Iterator operator++([[maybe_unused]] int postfix) {
        Iterator old = *this;
        operator++();
        return old;
      }

      /**
       * @brief Compares slot positions.
       * @param iter Iterator to compare with.
       * @return `true` if both point at the same slot.
       */
      SPECULA_CPU_GPU bool operator==(const Iterator &iter) const { return ptr == iter.ptr; }
      /**
       * @brief Compares slot positions.
       * @param iter Iterator to compare with.
       * @return `true` if the iterators point at different slots.
       */
      SPECULA_CPU_GPU bool operator!=(const Iterator &iter) const { return ptr != iter.ptr; }

      /**
       * @brief Returns the current entry.
       * @note The key is mutable through this reference; changing it corrupts the map.
       *
       * @return Reference to the key/value pair in the current slot.
       * @pre The iterator is not `end()`.
       */
      SPECULA_CPU_GPU std::pair<Key, Value> &operator*() { return ptr->value(); }
      /**
       * @brief Returns the current entry (const overload).
       * @return Const reference to the key/value pair in the current slot.
       * @pre The iterator is not `end()`.
       */
      SPECULA_CPU_GPU const std::pair<Key, Value> &operator*() const { return ptr->value(); }

      /**
       * @brief Accesses a member of the current entry.
       * @return Pointer to the key/value pair in the current slot.
       * @pre The iterator is not `end()`.
       */
      SPECULA_CPU_GPU std::pair<Key, Value> *operator->() { return &ptr->value(); }
      /**
       * @brief Accesses a member of the current entry (const overload).
       * @todo Returns `ptr->value()` (a reference) where a pointer is required, so this overload
       * fails to compile if instantiated; should be `&ptr->value()`. Inherited from pbrt-v4.
       *
       * @return Pointer to the key/value pair in the current slot.
       * @pre The iterator is not `end()`.
       */
      SPECULA_CPU_GPU const std::pair<Key, Value> *operator->() const { return ptr->value(); }

    private:
      friend class HashMap;
      Iterator(TableEntry *ptr, TableEntry *end) : ptr(ptr), end(end) {}
      TableEntry *ptr, *end;
    };

    /// @brief Iterator type.
    using iterator = Iterator;
    /**
     * @brief "Const" iterator type.
     * @note This is a `const Iterator` (an iterator that cannot be advanced), not an iterator
     * over const entries, and there are no `const` `begin()`/`end()` overloads.
     */
    using const_iterator = const iterator;

    /**
     * @brief Constructs an empty map with 8 slots.
     * @param alloc Allocator for the table; converted to `pmr::polymorphic_allocator<TableEntry>`.
     */
    HashMap(Allocator alloc) : table(8, alloc) {}
    /**
     * @brief Deleted copy constructor.
     * @param other Map that would be copied.
     */
    HashMap(const HashMap &other) = delete;
    /**
     * @brief Moves the table out of `other`.
     * @note `other` is not reset: its table is left empty (`capacity() == 0`) while `size()`
     * keeps the old count, and any lookup or insert into it is UB. Only destroy or reassign it.
     *
     * @param other Map to move from.
     */
    HashMap(HashMap &&other) = default;

    /// @brief Destroys all entries and releases the table.
    ~HashMap() = default;

    /**
     * @brief Deleted copy assignment.
     * @param other Map that would be copied.
     * @return Reference to `*this`.
     */
    HashMap &operator=(const HashMap &other) = delete;
    /**
     * @brief Move-assigns the table and entry count from `other`.
     * @note `other` keeps its old `size()`. With equal allocators its table is swapped with this
     * one's, leaving it inconsistent; only destroy or reassign it.
     *
     * @param other Map to move from.
     * @return Reference to `*this`.
     */
    HashMap &operator=(HashMap &&other) = default;

    /**
     * @brief Returns the number of stored entries.
     * @return Number of distinct keys inserted.
     */
    SPECULA_CPU_GPU [[nodiscard]] size_t size() const { return n_stored; }
    /**
     * @brief Returns the number of table slots.
     * @return Table size; always a power of two (or 0 after `clear()`).
     */
    SPECULA_CPU_GPU [[nodiscard]] size_t capacity() const { return table.size(); }

    /**
     * @brief Removes every entry.
     * @todo Leaves the table with zero slots, so any later `insert`, `has_key` or `operator[]`
     * indexes out of bounds (UB) instead of working on an empty map. Inherited from pbrt-v4.
     *
     * @post `size() == 0` and `capacity() == 0`.
     */
    void clear() {
      table.clear();
      n_stored = 0;
    }

    /**
     * @brief Inserts `key` mapped to `value`, overwriting the value if `key` is already present.
     *
     * Inserting a new key may grow and rehash the table (see @ref HashMap), which invalidates all
     * iterators and references. Overwriting an existing key leaves `size()` unchanged.
     *
     * @param key Key to insert; copied into the table.
     * @param value Value to store; copied into the table.
     * @post `has_key(key)` and `(*this)[key] == value`.
     */
    void insert(const Key &key, const Value &value) {
      size_t offset = find_offset(key);
      if (table[offset].has_value() == false) {
        if (3 * ++n_stored > capacity()) {
          grow();
          offset = find_offset(key);
        }
      }
      table[offset] = std::make_pair(key, value);
    }

    /**
     * @brief Returns whether `key` is present.
     * @param key Key to look up.
     * @return `true` if `key` has been inserted.
     */
    SPECULA_CPU_GPU bool has_key(const Key &key) const {
      return table[find_offset(key)].has_value();
    }

    /**
     * @brief Returns the value mapped to `key`.
     * @note Read-only and never inserts, unlike `std::unordered_map::operator[]`.
     *
     * @param key Key to look up.
     * @return Const reference to the stored value.
     * @pre `has_key(key)`; checked with `ASSERT`.
     */
    SPECULA_CPU_GPU const Value &operator[](const Key &key) const {
      size_t offset = find_offset(key);
      ASSERT(table[offset].has_value());
      return table[offset]->second;
    }

    /**
     * @brief Returns an iterator to the first occupied slot.
     * @return Iterator to the first entry, or `end()` if the map is empty.
     */
    SPECULA_CPU_GPU iterator begin() {
      Iterator iter(table.data(), table.data() + capacity());
      while (iter.ptr < iter.end && !iter.ptr->has_value()) {
        ++iter.ptr;
      }
      return iter;
    }

    /**
     * @brief Returns the past-the-end iterator.
     * @return Iterator one past the last table slot.
     */
    SPECULA_CPU_GPU iterator end() {
      return Iterator(table.data() + capacity(), table.data() + capacity());
    }

  private:
    SPECULA_CPU_GPU size_t find_offset(const Key &key) const {
      size_t base_offset = Hash()(key) & (capacity() - 1);
      for (int n_probes = 0;; ++n_probes) {
        size_t offset = (base_offset + n_probes / 2 + n_probes * n_probes / 2) & (capacity() - 1);
        if (table[offset].has_value() == false || key == table[offset]->first) {
          return offset;
        }
      }
    }

    void grow() {
      size_t current_capacity = capacity();
      pstd::vector<TableEntry> new_table(std::max<size_t>(64, 2 * current_capacity),
                                         table.get_allocator());
      size_t new_capacity = new_table.size();

      for (size_t i = 0; i < current_capacity; ++i) {
        if (!table[i].has_value()) {
          continue;
        }
        size_t base_offset = Hash()(table[i]->first) & (new_capacity - 1);
        for (int n_probes = 0;; ++n_probes) {
          size_t offset =
              (base_offset + n_probes / 2 + n_probes * n_probes / 2) & (new_capacity - 1);
          if (!new_table[offset]) {
            new_table[offset] = std::move(*table[i]);
            break;
          }
        }
      }
      table = std::move(new_table);
    }

    pstd::vector<TableEntry> table;
    size_t n_stored = 0;
  };

} // namespace specula

#endif // SPECULA_UTIL_CONTAINERS_HASH_MAP_HPP
