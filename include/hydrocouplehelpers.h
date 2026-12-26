/*!
 * \file hydrocouplehelpers.h
 * \author Caleb Buahin <caleb.buahin@gmail.com>
 * \version 2.0.0-beta.1
 * \brief Convenience helpers for the HydroCouple interface standard, and the
 * normative lifecycle transition tables.
 * \details This header is the single deliberate exception to the standard's
 * no-implementation rule: the interface headers (hydrocouple.h and companions)
 * contain only pure declarations, enums, and plain aggregates, while the small
 * executable conveniences that nearly every implementer and consumer would
 * otherwise rewrite — DataKind metadata, BufferDescriptor arithmetic, the
 * lifecycle transition tables, typed wrappers over the hyperslab API, and the
 * byte-order-aware readers and writers of a WKB byte stream — live here.
 * \details Everything here is non-normative and may be ignored, with one
 * exception: isValidComponentStatusTransition() and
 * isValidWorkflowStatusTransition() *are* the normative definition of the two
 * lifecycle state machines. An implementation need not call them, but it must not
 * perform a transition they reject.
 * \par License
 * This file and its associated files and libraries are free software.
 * You can redistribute them and/or modify them under the terms of the
 * MIT License. They are distributed in the hope that they will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the MIT License for details.
 * \copyright Copyright 2014-2026, Caleb Buahin, All rights reserved.
 * \date 2014-2026
 */

#ifndef HYDROCOUPLEHELPERS_H
#define HYDROCOUPLEHELPERS_H

#include "hydrocouple.h"
#include "hydrocouplespatialwkb.h"

#include <bit>
#include <cstddef>
#include <cstring>
#include <limits>
#include <span>
#include <type_traits>

/*!
 * These interfaces cross shared-library boundaries by design — a component
 * in one image hands its data items to an SDK or host living in another —
 * and dynamic_cast across images only works when a class's type_info is one
 * entity. Projects routinely build with -fvisibility=hidden, which would
 * give every image its own private copy of these typeinfos and make such
 * casts fail silently; forcing default visibility here keeps the RTTI
 * shared regardless of the including project's flags.
 */
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(default)
#endif

namespace HydroCouple
{
  //! Convenience helpers for the HydroCouple interface standard; non-normative
  //! except for the two lifecycle transition tables.
  namespace Helpers
  {
    /*!
     * \brief Size in bytes of one element of the given DataKind.
     * \param[in] kind is the element kind to query.
     * \returns The element size in bytes; 0 for String, Opaque, and Unknown.
     */
    constexpr int64_t dataKindSize(DataKind kind)
    {
      switch (kind)
      {
        case DataKind::Int8:
        case DataKind::UInt8:
        case DataKind::Boolean: return 1;
        case DataKind::Int16:
        case DataKind::UInt16:  return 2;
        case DataKind::Int32:
        case DataKind::UInt32:
        case DataKind::Float32: return 4;
        case DataKind::Int64:
        case DataKind::UInt64:
        case DataKind::Float64: return 8;
        default:                return 0;
      }
    }

    namespace Detail
    {
      //! The DataKind of a C++ element type, or Unknown when it has none.
      template <typename U>
      constexpr DataKind deduceDataKind()
      {
        if constexpr (std::is_same_v<U, bool>)
          return DataKind::Boolean;
        else if constexpr (std::is_integral_v<U>)
        {
          // By width and signedness, not by name: `long` and `long long` are
          // distinct types of the same width, and which one int64_t names
          // differs between platforms.
          constexpr bool isSigned = std::is_signed_v<U>;
          if constexpr (sizeof(U) == 1) return isSigned ? DataKind::Int8 : DataKind::UInt8;
          else if constexpr (sizeof(U) == 2) return isSigned ? DataKind::Int16 : DataKind::UInt16;
          else if constexpr (sizeof(U) == 4) return isSigned ? DataKind::Int32 : DataKind::UInt32;
          else if constexpr (sizeof(U) == 8) return isSigned ? DataKind::Int64 : DataKind::UInt64;
          else return DataKind::Unknown;
        }
        else if constexpr (std::is_same_v<U, float>)
          return DataKind::Float32;
        else if constexpr (std::is_same_v<U, double>)
          return DataKind::Float64;
        else if constexpr (std::is_same_v<U, std::string>)
          return DataKind::String;
        else
          return DataKind::Unknown;
      }
    }

    /*!
     * \brief DataKindOf maps a C++ type to its DataKind at compile time.
     * \details Every integer type maps by width and signedness (so `long`,
     * `long long` and `size_t` all have a kind), `float`/`double` to
     * Float32/Float64, `bool` to Boolean and `std::string` to String. Any other
     * type is a compile error rather than a silent Opaque: an Opaque descriptor
     * needs an element size the kind cannot supply, so describe opaque elements
     * with makeOpaqueContiguous() instead.
     * \tparam T is the C++ element type (cv-qualifiers are ignored).
     */
    template <typename T>
    struct DataKindOf
    {
      //! The DataKind of T.
      static constexpr DataKind kind = Detail::deduceDataKind<std::remove_cv_t<T>>();
      static_assert(kind != DataKind::Unknown,
                    "HydroCouple::Helpers::DataKindOf<T>: T has no DataKind. Use an "
                    "integer, float, double, bool or std::string element type, or "
                    "describe opaque elements with makeOpaqueContiguous().");
    };

    /*!
     * \brief Size in bytes of one element of a descriptor: its itemSizeBytes when set,
     * otherwise the kind's natural size (0 for an Opaque descriptor that failed to
     * set it, which every consumer must treat as an error).
     * \param[in] d is the descriptor to query.
     */
    [[nodiscard]] constexpr int64_t itemSize(const BufferDescriptor &d)
    {
      return d.itemSizeBytes > 0 ? d.itemSizeBytes : dataKindSize(d.kind);
    }

    /*!
     * \brief Checks that a descriptor's element size is consistent with its kind.
     * \details True when itemSizeBytes is 0 or equals the kind's natural size for
     * fixed-size kinds; when itemSizeBytes > 0 for Opaque; when itemSizeBytes is
     * sizeof(std::string) or 0 for String.
     */
    [[nodiscard]] constexpr bool hasValidItemSize(const BufferDescriptor &d)
    {
      switch (d.kind)
      {
        case DataKind::Unknown: return false;
        case DataKind::Opaque:  return d.itemSizeBytes > 0;
        case DataKind::String:  return d.itemSizeBytes == 0 ||
                                       d.itemSizeBytes == static_cast<int64_t>(sizeof(std::string));
        default:                return d.itemSizeBytes == 0 || d.itemSizeBytes == dataKindSize(d.kind);
      }
    }

    /*!
     * \brief Number of elements a BufferDescriptor describes (product of shape; 1 for rank 0).
     * \param[in] d is the descriptor to query.
     */
    [[nodiscard]] constexpr int64_t elementCount(const BufferDescriptor &d)
    {
      int64_t n = 1;
      for (int32_t k = 0; k < d.rank; ++k)
        n *= d.shape[k];
      return n;
    }

    /*!
     * \brief Checks whether a BufferDescriptor's layout is C-contiguous (row-major, packed).
     * \param[in] d is the descriptor to query.
     */
    [[nodiscard]] constexpr bool isContiguous(const BufferDescriptor &d)
    {
      if (d.stridesBytes == nullptr)
        return true;
      int64_t expected = itemSize(d);
      for (int32_t k = d.rank - 1; k >= 0; --k)
      {
        if (d.shape[k] != 1 && d.stridesBytes[k] != expected)
          return false;
        expected *= d.shape[k];
      }
      return true;
    }

    /*!
     * \brief Byte offset from a descriptor's base address of the element at the given index.
     * \param[in] d is the descriptor to query.
     * \param[in] index is the multi-dimensional element index; its length must equal d.rank.
     */
    [[nodiscard]] constexpr int64_t byteOffset(const BufferDescriptor &d, std::span<const int64_t> index)
    {
      int64_t offset = 0;
      if (d.stridesBytes == nullptr)
      {
        int64_t stride = itemSize(d);
        for (int32_t k = d.rank - 1; k >= 0; --k)
        {
          offset += index[static_cast<size_t>(k)] * stride;
          stride *= d.shape[k];
        }
      }
      else
      {
        for (int32_t k = 0; k < d.rank; ++k)
          offset += index[static_cast<size_t>(k)] * d.stridesBytes[k];
      }
      return offset;
    }

    /*!
     * \brief Total byte extent of a C-contiguous buffer of the descriptor's shape and kind.
     * \param[in] d is the descriptor to query.
     */
    [[nodiscard]] constexpr int64_t contiguousByteSize(const BufferDescriptor &d)
    {
      return elementCount(d) * itemSize(d);
    }

    /*!
     * \brief Builds a C-contiguous host BufferDescriptor.
     * \param[in] data is the base address of the buffer.
     * \param[in] kind is the element type.
     * \param[in] shape is the extent per dimension; the pointed-to array must outlive the descriptor.
     */
    [[nodiscard]] constexpr BufferDescriptor makeContiguous(void *data, DataKind kind, std::span<const int64_t> shape)
    {
      BufferDescriptor d;
      d.data = data;
      d.kind = kind;
      d.rank = static_cast<int32_t>(shape.size());
      d.shape = shape.data();
      d.itemSizeBytes = dataKindSize(kind);
      return d;
    }

    /*!
     * \brief Builds a C-contiguous host BufferDescriptor over opaque elements.
     * \param[in] data is the base address of the buffer.
     * \param[in] itemSizeBytes is the size of one element; must be positive.
     * \param[in] shape is the extent per dimension; the pointed-to array must outlive the descriptor.
     */
    [[nodiscard]] constexpr BufferDescriptor makeOpaqueContiguous(void *data, int64_t itemSizeBytes, std::span<const int64_t> shape)
    {
      BufferDescriptor d;
      d.data = data;
      d.kind = DataKind::Opaque;
      d.rank = static_cast<int32_t>(shape.size());
      d.shape = shape.data();
      d.itemSizeBytes = itemSizeBytes;
      return d;
    }

    /*!
     * \brief Encodes the normative component lifecycle state machine.
     * \details Normative (the exception in this header): implementations must not
     * perform status transitions for which this function returns false.
     * \param[in] from is the current status.
     * \param[in] to is the proposed next status.
     * \returns True if the transition is legal.
     */
    [[nodiscard]] constexpr bool isValidComponentStatusTransition(IModelComponent::ComponentStatus from,
                                                                  IModelComponent::ComponentStatus to)
    {
      using CS = IModelComponent::ComponentStatus;

      // An unrecoverable error can be detected in any state but the terminal
      // one -- most visibly by a proxy whose peer dies while it rests at
      // Updated or Done (IProxyModelComponent's failure semantics), or by a
      // component whose arguments cannot even be read. Failed is therefore
      // reachable from everything except Finished (and itself).
      if (to == CS::Failed)
        return from != CS::Finished && from != CS::Failed;

      switch (from)
      {
        case CS::Created:        return to == CS::Initializing;
        case CS::Initializing:   return to == CS::Initialized || to == CS::Failed;
        case CS::Initialized:    return to == CS::Validating || to == CS::Initializing ||
                                        to == CS::Finishing;
        case CS::Validating:     return to == CS::Valid || to == CS::Invalid;
        case CS::Valid:          return to == CS::Preparing || to == CS::Validating ||
                                        to == CS::Finishing;
        case CS::Invalid:        return to == CS::Validating || to == CS::Finishing;
        case CS::Preparing:      return to == CS::Updated || to == CS::Failed;
        case CS::Updating:       return to == CS::Updated || to == CS::Done ||
                                        to == CS::WaitingForData || to == CS::Failed;
        case CS::WaitingForData: return to == CS::Updating || to == CS::Failed;
        case CS::Updated:        return to == CS::Updating || to == CS::Checkpointing ||
                                        to == CS::Finishing;
        // Checkpointing returns to the state it was entered from (Updated or Done);
        // a successful restoreState() always lands in Updated.
        case CS::Checkpointing:  return to == CS::Updated || to == CS::Done || to == CS::Failed;
        case CS::Done:           return to == CS::Checkpointing || to == CS::Finishing;
        case CS::Finishing:      return to == CS::Finished || to == CS::Created;
        case CS::Finished:       return false;
        case CS::Failed:         return to == CS::Initializing || to == CS::Finishing;
      }
      return false;
    }

    /*!
     * \brief Encodes the normative workflow lifecycle state machine.
     * \details Normative (the exception in this header): implementations must not
     * perform status transitions for which this function returns false.
     * \param[in] from is the current status.
     * \param[in] to is the proposed next status.
     * \returns True if the transition is legal.
     */
    [[nodiscard]] constexpr bool isValidWorkflowStatusTransition(IWorkflowComponent::WorkflowStatus from,
                                                                 IWorkflowComponent::WorkflowStatus to)
    {
      using WS = IWorkflowComponent::WorkflowStatus;

      // As for components: a workflow can learn of an unrecoverable failure
      // (a managed component's, a transport's) in any non-terminal state.
      if (to == WS::Failed)
        return from != WS::Finished && from != WS::Failed;

      switch (from)
      {
        case WS::Created:      return to == WS::Initializing;
        case WS::Initializing: return to == WS::Initialized || to == WS::Failed;
        case WS::Initialized:  return to == WS::Validating || to == WS::Initializing ||
                                      to == WS::Finishing;
        case WS::Validating:   return to == WS::Validated || to == WS::Invalid;
        case WS::Validated:    return to == WS::Preparing || to == WS::Validating ||
                                      to == WS::Finishing;
        // A composition with problems can be fixed and validated again, exactly
        // as a component's Invalid can; only an unrecoverable error is Failed.
        case WS::Invalid:      return to == WS::Validating || to == WS::Finishing;
        case WS::Preparing:    return to == WS::Prepared || to == WS::Failed;
        case WS::Prepared:     return to == WS::Updating || to == WS::Finishing;
        case WS::Updating:     return to == WS::Updated || to == WS::Paused ||
                                      to == WS::Done || to == WS::Failed;
        case WS::Updated:      return to == WS::Updating || to == WS::Finishing;
        case WS::Paused:       return to == WS::Updated || to == WS::Finishing;
        case WS::Done:         return to == WS::Finishing;
        case WS::Finishing:    return to == WS::Finished;
        case WS::Finished:     return false;
        case WS::Failed:       return to == WS::Initializing || to == WS::Finishing;
      }
      return false;
    }

    /*!
     * \brief Typed convenience: reads the single element at the given index of a data item.
     * \tparam T is the C++ element type; DataKindOf<T>::kind must equal item.dataKind().
     * \param[in] item is the data item to read from.
     * \param[out] value receives the element.
     * \param[in] index is the full multi-dimensional element index.
     * \returns True on success.
     */
    template <typename T>
    [[nodiscard]] bool getValue(const IComponentDataItem &item, T &value, std::span<const int64_t> index)
    {
      std::vector<int64_t> ones(index.size(), 1);
      const int64_t one = 1;
      return item.getValuesInto(makeContiguous(&value, DataKindOf<T>::kind, std::span<const int64_t>(&one, 1)),
                                index, ones);
    }

    /*!
     * \brief Typed convenience: writes the single element at the given index of a data item.
     * \tparam T is the C++ element type; DataKindOf<T>::kind must equal item.dataKind().
     * \param[in] item is the data item to write to.
     * \param[in] value is the element to write.
     * \param[in] index is the full multi-dimensional element index.
     * \returns True on success.
     */
    template <typename T>
    [[nodiscard]] bool setValue(IComponentDataItem &item, const T &value, std::span<const int64_t> index)
    {
      std::vector<int64_t> ones(index.size(), 1);
      const int64_t one = 1;
      return item.setValuesFrom(makeContiguous(const_cast<T *>(&value), DataKindOf<T>::kind, std::span<const int64_t>(&one, 1)),
                                index, ones);
    }

    /*!
     * \brief Typed convenience: reads a hyperslab into a flat contiguous span in C order.
     * \tparam T is the C++ element type; DataKindOf<T>::kind must equal item.dataKind().
     * \param[in] item is the data item to read from.
     * \param[out] destination receives the selection; its size must equal the product of count.
     * \param[in] start is the first index of the selection in each dimension.
     * \param[in] count is the selection extent in each dimension.
     * \returns True on success.
     */
    template <typename T>
    [[nodiscard]] bool getValues(const IComponentDataItem &item, std::span<T> destination,
                                 std::span<const int64_t> start, std::span<const int64_t> count)
    {
      return item.getValuesInto(makeContiguous(destination.data(), DataKindOf<T>::kind, count), start, count);
    }

    /*!
     * \brief Typed convenience: writes a hyperslab from a flat contiguous span in C order.
     * \tparam T is the C++ element type; DataKindOf<T>::kind must equal item.dataKind().
     * \param[in] item is the data item to write to.
     * \param[in] source provides the selection; its size must equal the product of count.
     * \param[in] start is the first index of the selection in each dimension.
     * \param[in] count is the selection extent in each dimension.
     * \returns True on success.
     */
    template <typename T>
    [[nodiscard]] bool setValues(IComponentDataItem &item, std::span<const T> source,
                                 std::span<const int64_t> start, std::span<const int64_t> count)
    {
      return item.setValuesFrom(makeContiguous(const_cast<T *>(source.data()), DataKindOf<T>::kind, count), start, count);
    }

    // ========================================================================
    // Well-Known Binary: type codes and the byte stream
    // ========================================================================
    //
    // The executable half of hydrocouplespatialwkb.h, which holds the type codes and the
    // decoded structures. A WKB stream is packed: values sit at any offset, in the byte
    // order the geometry's first byte names. Each wkbRead or wkbWrite function handles one
    // value at \c offset and moves \c offset past it; it returns false, and leaves
    // \c offset, its output and the buffer alone, when the bytes cannot hold the value.

    /*!
     * \brief The type code without its Z/M offset: 1 for every kind of point, 3 for every
     * kind of polygon.
     */
    [[nodiscard]] constexpr uint32_t wkbBaseType(Spatial::WKB::WKBGeometryType type) noexcept
    {
      return static_cast<uint32_t>(type) % 1000u;
    }

    /*!
     * \brief Whether geometries of this type carry a z-coordinate (codes 1000+ and 3000+).
     */
    [[nodiscard]] constexpr bool wkbHasZ(Spatial::WKB::WKBGeometryType type) noexcept
    {
      const uint32_t offset = static_cast<uint32_t>(type) / 1000u;
      return offset == 1u || offset == 3u;
    }

    /*!
     * \brief Whether geometries of this type carry a measure (codes 2000+ and 3000+).
     */
    [[nodiscard]] constexpr bool wkbHasM(Spatial::WKB::WKBGeometryType type) noexcept
    {
      const uint32_t offset = static_cast<uint32_t>(type) / 1000u;
      return offset == 2u || offset == 3u;
    }

    /*!
     * \brief Number of doubles in one coordinate tuple of this type: 2, 3 or 4.
     */
    [[nodiscard]] constexpr uint32_t wkbCoordinateDimension(Spatial::WKB::WKBGeometryType type) noexcept
    {
      return 2u + (wkbHasZ(type) ? 1u : 0u) + (wkbHasM(type) ? 1u : 0u);
    }

    /*!
     * \brief Whether a code read from a stream is one of the Spatial::WKB::WKBGeometryType values.
     * \details False for the curve types, for an EWKB code with flag bits, and for anything
     * else this header has no structure for.
     */
    [[nodiscard]] constexpr bool wkbIsValidType(Spatial::WKB::WKBGeometryType type) noexcept
    {
      const uint32_t code = static_cast<uint32_t>(type);
      const uint32_t base = code % 1000u;
      return code / 1000u <= 3u && ((base >= 1u && base <= 7u) || (base >= 15u && base <= 17u));
    }

    /*!
     * \brief The byte order of the machine: the one that needs no swapping.
     */
    [[nodiscard]] constexpr Spatial::WKB::WKBByteOrder wkbNativeByteOrder() noexcept
    {
      return std::endian::native == std::endian::big ? Spatial::WKB::WKBByteOrder::wkbXDR : Spatial::WKB::WKBByteOrder::wkbNDR;
    }

    /*!
     * \brief Reads a 32-bit unsigned integer (a type code or a count).
     * \param bytes the stream.
     * \param[in,out] offset where the value starts; moved past it on success.
     * \param order the byte order the value is stored in.
     * \param[out] value the value read.
     * \returns false if fewer than four bytes remain at \c offset.
     */
    [[nodiscard]] inline bool wkbReadUInt32(std::span<const unsigned char> bytes, std::size_t &offset,
                                            Spatial::WKB::WKBByteOrder order, uint32_t &value) noexcept
    {
      if (offset > bytes.size() || bytes.size() - offset < 4)
        return false;
      const unsigned char *p = bytes.data() + offset;
      uint32_t result = 0;
      for (std::size_t i = 0; i < 4; ++i)
        result = (result << 8) | p[order == Spatial::WKB::WKBByteOrder::wkbNDR ? 3 - i : i];
      value = result;
      offset += 4;
      return true;
    }

    /*!
     * \brief Reads an IEEE 754 double (one coordinate).
     * \param bytes the stream.
     * \param[in,out] offset where the value starts; moved past it on success.
     * \param order the byte order the value is stored in.
     * \param[out] value the value read.
     * \returns false if fewer than eight bytes remain at \c offset.
     */
    [[nodiscard]] inline bool wkbReadDouble(std::span<const unsigned char> bytes, std::size_t &offset,
                                            Spatial::WKB::WKBByteOrder order, double &value) noexcept
    {
      if (offset > bytes.size() || bytes.size() - offset < 8)
        return false;
      const unsigned char *p = bytes.data() + offset;
      uint64_t bits = 0;
      for (std::size_t i = 0; i < 8; ++i)
        bits = (bits << 8) | p[order == Spatial::WKB::WKBByteOrder::wkbNDR ? 7 - i : i];
      std::memcpy(&value, &bits, sizeof(double));
      offset += 8;
      return true;
    }

    /*!
     * \brief Reads the header of a geometry: its byte order, then its type code.
     * \param bytes the stream.
     * \param[in,out] offset where the geometry starts; moved to its first count or
     * coordinate on success.
     * \param[out] order the geometry's byte order, to pass to the reads that follow.
     * \param[out] type the geometry's type code, as stored. Check it with wkbIsValidType()
     * before trusting it.
     * \returns false if fewer than Spatial::WKB::WKBHeaderSize bytes remain, or the first byte is not a
     * byte order.
     */
    [[nodiscard]] inline bool wkbReadHeader(std::span<const unsigned char> bytes, std::size_t &offset,
                                            Spatial::WKB::WKBByteOrder &order, Spatial::WKB::WKBGeometryType &type) noexcept
    {
      if (offset > bytes.size() || bytes.size() - offset < Spatial::WKB::WKBHeaderSize)
        return false;
      const unsigned char first = bytes[offset];
      if (first > 1)
        return false;
      const Spatial::WKB::WKBByteOrder stored = static_cast<Spatial::WKB::WKBByteOrder>(first);
      std::size_t next = offset + 1;
      uint32_t code = 0;
      if (!wkbReadUInt32(bytes, next, stored, code))
        return false;
      order = stored;
      type = static_cast<Spatial::WKB::WKBGeometryType>(code);
      offset = next;
      return true;
    }

    /*!
     * \brief Reads a run of coordinate tuples into an array of Point, PointZ, PointM or
     * PointZM.
     * \param bytes the stream.
     * \param[in,out] offset where the first coordinate starts; moved past the last on success.
     * \param order the byte order of the geometry the tuples belong to.
     * \param[out] points receives \c count tuples; may be null when \c count is 0.
     * \param count number of tuples, as read from the stream. It is checked against the
     * bytes that remain before anything is written, so a count from a damaged stream
     * cannot run past the end.
     * \returns false if the stream holds fewer than \c count tuples at \c offset.
     */
    template <typename PointType>
    [[nodiscard]] inline bool wkbReadPoints(std::span<const unsigned char> bytes, std::size_t &offset,
                                            Spatial::WKB::WKBByteOrder order, PointType *points, uint32_t count) noexcept
    {
      static_assert(std::is_trivially_copyable_v<PointType> && sizeof(PointType) % sizeof(double) == 0 &&
                        sizeof(PointType) >= 2 * sizeof(double) && sizeof(PointType) <= 4 * sizeof(double),
                    "PointType must be Point, PointZ, PointM or PointZM");
      constexpr std::size_t dimension = sizeof(PointType) / sizeof(double);
      if (offset > bytes.size() || (bytes.size() - offset) / (8 * dimension) < count)
        return false;
      if (count > 0 && !points)
        return false;
      std::size_t next = offset;
      for (uint32_t i = 0; i < count; ++i)
      {
        double tuple[4] = {};
        for (std::size_t d = 0; d < dimension; ++d)
        {
          if (!wkbReadDouble(bytes, next, order, tuple[d]))
            return false;
        }
        std::memcpy(points + i, tuple, sizeof(PointType));
      }
      offset = next;
      return true;
    }

    /*!
     * \brief Writes a 32-bit unsigned integer (a type code or a count).
     * \param bytes the buffer to write into.
     * \param[in,out] offset where to write; moved past the value on success.
     * \param order the byte order to store the value in.
     * \param value the value.
     * \returns false if fewer than four bytes remain at \c offset.
     */
    [[nodiscard]] inline bool wkbWriteUInt32(std::span<unsigned char> bytes, std::size_t &offset,
                                             Spatial::WKB::WKBByteOrder order, uint32_t value) noexcept
    {
      if (offset > bytes.size() || bytes.size() - offset < 4)
        return false;
      unsigned char *p = bytes.data() + offset;
      for (std::size_t i = 0; i < 4; ++i)
        p[order == Spatial::WKB::WKBByteOrder::wkbNDR ? i : 3 - i] = static_cast<unsigned char>((value >> (8 * i)) & 0xFFu);
      offset += 4;
      return true;
    }

    /*!
     * \brief Writes an IEEE 754 double (one coordinate).
     * \param bytes the buffer to write into.
     * \param[in,out] offset where to write; moved past the value on success.
     * \param order the byte order to store the value in.
     * \param value the value.
     * \returns false if fewer than eight bytes remain at \c offset.
     */
    [[nodiscard]] inline bool wkbWriteDouble(std::span<unsigned char> bytes, std::size_t &offset,
                                             Spatial::WKB::WKBByteOrder order, double value) noexcept
    {
      if (offset > bytes.size() || bytes.size() - offset < 8)
        return false;
      uint64_t bits = 0;
      std::memcpy(&bits, &value, sizeof(double));
      unsigned char *p = bytes.data() + offset;
      for (std::size_t i = 0; i < 8; ++i)
        p[order == Spatial::WKB::WKBByteOrder::wkbNDR ? i : 7 - i] = static_cast<unsigned char>((bits >> (8 * i)) & 0xFFu);
      offset += 8;
      return true;
    }

    /*!
     * \brief Writes the header of a geometry: its byte order, then its type code.
     * \param bytes the buffer to write into.
     * \param[in,out] offset where the geometry starts; moved past the header on success.
     * \param order the byte order of the geometry, used for the type code and to be used
     * for everything written after it.
     * \param type the geometry's type code.
     * \returns false if fewer than Spatial::WKB::WKBHeaderSize bytes remain at \c offset.
     */
    [[nodiscard]] inline bool wkbWriteHeader(std::span<unsigned char> bytes, std::size_t &offset,
                                             Spatial::WKB::WKBByteOrder order, Spatial::WKB::WKBGeometryType type) noexcept
    {
      if (offset > bytes.size() || bytes.size() - offset < Spatial::WKB::WKBHeaderSize)
        return false;
      bytes[offset] = static_cast<unsigned char>(order);
      std::size_t next = offset + 1;
      if (!wkbWriteUInt32(bytes, next, order, static_cast<uint32_t>(type)))
        return false;
      offset = next;
      return true;
    }

    /*!
     * \brief Writes a run of coordinate tuples from an array of Point, PointZ, PointM or
     * PointZM.
     * \param bytes the buffer to write into.
     * \param[in,out] offset where to write; moved past the last coordinate on success.
     * \param order the byte order of the geometry the tuples belong to.
     * \param points \c count tuples; may be null when \c count is 0.
     * \param count number of tuples.
     * \returns false, having written nothing, if the buffer cannot hold \c count tuples at
     * \c offset.
     */
    template <typename PointType>
    [[nodiscard]] inline bool wkbWritePoints(std::span<unsigned char> bytes, std::size_t &offset,
                                             Spatial::WKB::WKBByteOrder order, const PointType *points, uint32_t count) noexcept
    {
      static_assert(std::is_trivially_copyable_v<PointType> && sizeof(PointType) % sizeof(double) == 0 &&
                        sizeof(PointType) >= 2 * sizeof(double) && sizeof(PointType) <= 4 * sizeof(double),
                    "PointType must be Point, PointZ, PointM or PointZM");
      constexpr std::size_t dimension = sizeof(PointType) / sizeof(double);
      if (offset > bytes.size() || (bytes.size() - offset) / (8 * dimension) < count)
        return false;
      if (count > 0 && !points)
        return false;
      std::size_t next = offset;
      for (uint32_t i = 0; i < count; ++i)
      {
        double tuple[4] = {};
        std::memcpy(tuple, points + i, sizeof(PointType));
        for (std::size_t d = 0; d < dimension; ++d)
        {
          if (!wkbWriteDouble(bytes, next, order, tuple[d]))
            return false;
        }
      }
      offset = next;
      return true;
    }

    static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double) == 8,
                  "WKB coordinates are IEEE 754 binary64 values");
  }
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

#endif // HYDROCOUPLEHELPERS_H
