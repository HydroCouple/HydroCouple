/*!
 * \file hydrocouplespatialwkb.h
 * \author Caleb Buahin <caleb.buahin@gmail.com>
 * \version 2.0.0-beta.1
 * \brief Well-Known Binary (WKB) geometry: type codes, the decoded building blocks, and
 *        byte-order-aware reading and writing of the byte stream.
 * \details OGC Simple Features Access (SFA, part 1) defines WKB as the binary exchange form
 * of a geometry; it is what HydroCouple::Spatial::IGeometry::getWKB() returns. This header
 * has two parts, both in the namespace HydroCouple::Spatial::WKB, and no third:
 *
 * - the byte order and geometry type codes of the standard (WKBByteOrder, WKBGeometryType);
 * - the standard's building blocks (Point, LinearRing, WKBPoint, WKBPolygon, ...) as plain
 *   structures that hold a geometry once it has been \e decoded;
 * - nothing executable: like the other interface headers, this one holds declarations
 *   only. The functions that read and write a WKB byte stream (wkbReadHeader(),
 *   wkbReadPoints(), wkbWriteDouble(), ...) and that take a type code apart (wkbHasZ(),
 *   wkbIsValidType(), ...) are in hydrocouplehelpers.h, in HydroCouple::Helpers.
 *
 * \par The byte stream is not the structures
 * A WKB stream is packed and has variable length. Every geometry starts with a 5-byte
 * header: one byte of byte order, then the type code as a 32-bit unsigned integer in that
 * order. Counts are 32-bit unsigned integers, coordinates are IEEE 754 doubles, nothing is
 * aligned or padded, and the elements of a sequence follow their count in line. A point is
 * 21 bytes, with its coordinates at offset 5. Each geometry nested in a collection carries
 * its own header and may use its own byte order.
 *
 * The structures below follow the standard's definitions field for field, but a compiler
 * aligns them (a WKBPoint is 24 bytes with its coordinates at offset 8), and they hold a
 * sequence as a count and a pointer. They must never be laid over the bytes of a stream.
 * Read a stream value by value, with the wkbRead functions of hydrocouplehelpers.h or
 * any other reader that honors the byte order, into these structures or anywhere else.
 *
 * \par Scope
 * The type codes are those of ISO/SFA WKB: the base code plus 1000 for Z, 2000 for M and
 * 3000 for ZM. The curve types (codes 8 to 14) have no structures here. PostGIS EWKB, which
 * marks Z, M and an SRID with the high bits of the type code, is not WKB:
 * HydroCouple::Helpers::wkbIsValidType() is false for such a code.
 *
 * The header is plain data. It defines no interface and is not part of the component ABI.
 * \par License
 * This file and its associated files and libraries are free software.
 * You can redistribute them and/or modify them under the terms of the
 * MIT License. They are distributed in the hope that they will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the MIT License for details.
 * \copyright Copyright 2014-2026, Caleb Buahin, All rights reserved.
 * \date 2014-2026
 */

#ifndef HYDROCOUPLESPATIALWKB_H
#define HYDROCOUPLESPATIALWKB_H

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace HydroCouple
{
  namespace Spatial
  {
    /*!
     * \brief Well-Known Binary geometry: type codes and decoded structures.
     */
    namespace WKB
    {
      union WKBGeometry;
      union WKBGeometryZ;
      union WKBGeometryM;
      union WKBGeometryZM;

      // ======================================================================
      // Coordinate tuples
      // ======================================================================

      /*!
       * \brief A 2D point with x and y coordinates.
       */
      struct Point
      {
        double x; //!< The x-coordinate.
        double y; //!< The y-coordinate.
      };

      /*!
       * \brief A 3D point with x, y, and z coordinates.
       */
      struct PointZ
      {
        double x; //!< The x-coordinate.
        double y; //!< The y-coordinate.
        double z; //!< The z-coordinate (elevation).
      };

      /*!
       * \brief A 2D point with x, y, and an associated measure (m) value.
       */
      struct PointM
      {
        double x; //!< The x-coordinate.
        double y; //!< The y-coordinate.
        double m; //!< The measure value.
      };

      /*!
       * \brief A 3D point with x, y, z coordinates and an associated measure (m) value.
       */
      struct PointZM
      {
        double x; //!< The x-coordinate.
        double y; //!< The y-coordinate.
        double z; //!< The z-coordinate (elevation).
        double m; //!< The measure value.
      };

      /*!
       * \brief A closed sequence of 2D Points forming a ring boundary.
       * \details Non-owning: \c points refers to \c numPoints tuples the caller keeps alive.
       */
      struct LinearRing
      {
        uint32_t numPoints; //!< Number of points; the last repeats the first.
        Point *points;      //!< The points, in order.
      };

      /*!
       * \brief A closed sequence of 3D PointZ values forming a ring boundary.
       */
      struct LinearRingZ
      {
        uint32_t numPoints; //!< Number of points; the last repeats the first.
        PointZ *points;     //!< The points, in order.
      };

      /*!
       * \brief A closed sequence of PointM values forming a ring boundary with measures.
       */
      struct LinearRingM
      {
        uint32_t numPoints; //!< Number of points; the last repeats the first.
        PointM *points;     //!< The points, in order.
      };

      /*!
       * \brief A closed sequence of PointZM values forming a ring boundary with z and measure.
       */
      struct LinearRingZM
      {
        uint32_t numPoints; //!< Number of points; the last repeats the first.
        PointZM *points;    //!< The points, in order.
      };

      // ======================================================================
      // Codes
      // ======================================================================

      /*!
       * \brief The WKBByteOrder enum class is the first byte of every WKB geometry: the byte
       * order of the integers and doubles that follow it.
       */
      enum class WKBByteOrder : uint8_t
      {
        wkbXDR = 0, //!< Big endian.
        wkbNDR = 1  //!< Little endian.
      };

      /*!
       * \brief The WKBGeometryType enum class enumerates the WKB geometry type codes that have
       * a structure in this header.
       * \details The values equal those of HydroCouple::Spatial::IGeometry::GeometryType for the
       * same geometry.
       */
      enum class WKBGeometryType : uint32_t
      {
        wkbPoint = 1,
        wkbLineString = 2,
        wkbPolygon = 3,
        wkbMultiPoint = 4,
        wkbMultiLineString = 5,
        wkbMultiPolygon = 6,
        wkbGeometryCollection = 7,
        wkbPolyhedralSurface = 15,
        wkbTIN = 16,
        wkbTriangle = 17,

        wkbPointZ = 1001,
        wkbLineStringZ = 1002,
        wkbPolygonZ = 1003,
        wkbMultiPointZ = 1004,
        wkbMultiLineStringZ = 1005,
        wkbMultiPolygonZ = 1006,
        wkbGeometryCollectionZ = 1007,
        wkbPolyhedralSurfaceZ = 1015,
        wkbTINZ = 1016,
        wkbTriangleZ = 1017,

        wkbPointM = 2001,
        wkbLineStringM = 2002,
        wkbPolygonM = 2003,
        wkbMultiPointM = 2004,
        wkbMultiLineStringM = 2005,
        wkbMultiPolygonM = 2006,
        wkbGeometryCollectionM = 2007,
        wkbPolyhedralSurfaceM = 2015,
        wkbTINM = 2016,
        wkbTriangleM = 2017,

        wkbPointZM = 3001,
        wkbLineStringZM = 3002,
        wkbPolygonZM = 3003,
        wkbMultiPointZM = 3004,
        wkbMultiLineStringZM = 3005,
        wkbMultiPolygonZM = 3006,
        wkbGeometryCollectionZM = 3007,
        wkbPolyhedralSurfaceZM = 3015,
        wkbTINZM = 3016,
        wkbTriangleZM = 3017
      };

      // ======================================================================
      // Decoded geometries
      // ======================================================================
      //
      // One structure per geometry type, with the fields of the standard's definition in
      // the standard's order. Each begins with byteOrder and wkbType, so the type of any
      // member of a WKBGeometry union can be read through its header member.
      //
      // The structures own nothing. A pointer refers to as many elements as the count
      // beside it, in storage the caller provides and keeps alive.

      /*!
       * \brief The two fields every decoded geometry begins with.
       */
      struct WKBHeader
      {
        WKBByteOrder byteOrder;  //!< Byte order of the stream the geometry was read from or is to be written in.
        WKBGeometryType wkbType; //!< The geometry's type code.
      };

      // -- Point -------------------------------------------------------------

      /*!
       * \brief A decoded point (type code 1).
       */
      struct WKBPoint
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPoint; //!< The code wkbType holds in a WKBPoint.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        Point point; //!< The coordinates.
      };

      /*!
       * \brief A decoded point with z-coordinates (type code 1001).
       */
      struct WKBPointZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPointZ; //!< The code wkbType holds in a WKBPointZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        PointZ point; //!< The coordinates.
      };

      /*!
       * \brief A decoded point with measures (type code 2001).
       */
      struct WKBPointM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPointM; //!< The code wkbType holds in a WKBPointM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        PointM point; //!< The coordinates.
      };

      /*!
       * \brief A decoded point with z-coordinates and measures (type code 3001).
       */
      struct WKBPointZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPointZM; //!< The code wkbType holds in a WKBPointZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        PointZM point; //!< The coordinates.
      };

      // -- LineString --------------------------------------------------------

      /*!
       * \brief A decoded line string (type code 2).
       */
      struct WKBLineString
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbLineString; //!< The code wkbType holds in a WKBLineString.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPoints; //!< Number of points.
        Point *points; //!< The points, in order.
      };

      /*!
       * \brief A decoded line string with z-coordinates (type code 1002).
       */
      struct WKBLineStringZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbLineStringZ; //!< The code wkbType holds in a WKBLineStringZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPoints; //!< Number of points.
        PointZ *points; //!< The points, in order.
      };

      /*!
       * \brief A decoded line string with measures (type code 2002).
       */
      struct WKBLineStringM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbLineStringM; //!< The code wkbType holds in a WKBLineStringM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPoints; //!< Number of points.
        PointM *points; //!< The points, in order.
      };

      /*!
       * \brief A decoded line string with z-coordinates and measures (type code 3002).
       */
      struct WKBLineStringZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbLineStringZM; //!< The code wkbType holds in a WKBLineStringZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPoints; //!< Number of points.
        PointZM *points; //!< The points, in order.
      };

      // -- Polygon -----------------------------------------------------------

      /*!
       * \brief A decoded polygon defined by linear rings (type code 3).
       */
      struct WKBPolygon
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPolygon; //!< The code wkbType holds in a WKBPolygon.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numRings; //!< Number of rings: the exterior ring, then any interior rings.
        LinearRing *rings; //!< The rings.
      };

      /*!
       * \brief A decoded polygon defined by linear rings with z-coordinates (type code 1003).
       */
      struct WKBPolygonZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPolygonZ; //!< The code wkbType holds in a WKBPolygonZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numRings; //!< Number of rings: the exterior ring, then any interior rings.
        LinearRingZ *rings; //!< The rings.
      };

      /*!
       * \brief A decoded polygon defined by linear rings with measures (type code 2003).
       */
      struct WKBPolygonM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPolygonM; //!< The code wkbType holds in a WKBPolygonM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numRings; //!< Number of rings: the exterior ring, then any interior rings.
        LinearRingM *rings; //!< The rings.
      };

      /*!
       * \brief A decoded polygon defined by linear rings with z-coordinates and measures (type code 3003).
       */
      struct WKBPolygonZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPolygonZM; //!< The code wkbType holds in a WKBPolygonZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numRings; //!< Number of rings: the exterior ring, then any interior rings.
        LinearRingZM *rings; //!< The rings.
      };

      // -- Triangle ----------------------------------------------------------

      /*!
       * \brief A decoded triangle: a polygon of one exterior ring of four points (type code 17).
       */
      struct WKBTriangle
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbTriangle; //!< The code wkbType holds in a WKBTriangle.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numRings; //!< Number of rings: 1.
        LinearRing *rings; //!< The exterior ring, of four points.
      };

      /*!
       * \brief A decoded triangle: a polygon of one exterior ring of four points with z-coordinates (type code 1017).
       */
      struct WKBTriangleZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbTriangleZ; //!< The code wkbType holds in a WKBTriangleZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numRings; //!< Number of rings: 1.
        LinearRingZ *rings; //!< The exterior ring, of four points.
      };

      /*!
       * \brief A decoded triangle: a polygon of one exterior ring of four points with measures (type code 2017).
       */
      struct WKBTriangleM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbTriangleM; //!< The code wkbType holds in a WKBTriangleM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numRings; //!< Number of rings: 1.
        LinearRingM *rings; //!< The exterior ring, of four points.
      };

      /*!
       * \brief A decoded triangle: a polygon of one exterior ring of four points with z-coordinates and measures (type code 3017).
       */
      struct WKBTriangleZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbTriangleZM; //!< The code wkbType holds in a WKBTriangleZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numRings; //!< Number of rings: 1.
        LinearRingZM *rings; //!< The exterior ring, of four points.
      };

      // -- PolyhedralSurface -------------------------------------------------

      /*!
       * \brief A decoded polyhedral surface: a collection of polygon patches (type code 15).
       */
      struct WKBPolyhedralSurface
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPolyhedralSurface; //!< The code wkbType holds in a WKBPolyhedralSurface.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of patches.
        WKBPolygon *polygons; //!< The patches.
      };

      /*!
       * \brief A decoded polyhedral surface: a collection of polygon patches with z-coordinates (type code 1015).
       */
      struct WKBPolyhedralSurfaceZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPolyhedralSurfaceZ; //!< The code wkbType holds in a WKBPolyhedralSurfaceZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of patches.
        WKBPolygonZ *polygons; //!< The patches.
      };

      /*!
       * \brief A decoded polyhedral surface: a collection of polygon patches with measures (type code 2015).
       */
      struct WKBPolyhedralSurfaceM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPolyhedralSurfaceM; //!< The code wkbType holds in a WKBPolyhedralSurfaceM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of patches.
        WKBPolygonM *polygons; //!< The patches.
      };

      /*!
       * \brief A decoded polyhedral surface: a collection of polygon patches with z-coordinates and measures (type code 3015).
       */
      struct WKBPolyhedralSurfaceZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbPolyhedralSurfaceZM; //!< The code wkbType holds in a WKBPolyhedralSurfaceZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of patches.
        WKBPolygonZM *polygons; //!< The patches.
      };

      // -- TIN ---------------------------------------------------------------

      /*!
       * \brief A decoded triangulated irregular network: a collection of triangle patches (type code 16).
       */
      struct WKBTIN
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbTIN; //!< The code wkbType holds in a WKBTIN.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of patches.
        WKBPolygon *polygons; //!< The patches; each holds the type code its own header gave.
      };

      /*!
       * \brief A decoded triangulated irregular network: a collection of triangle patches with z-coordinates (type code 1016).
       */
      struct WKBTINZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbTINZ; //!< The code wkbType holds in a WKBTINZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of patches.
        WKBPolygonZ *polygons; //!< The patches; each holds the type code its own header gave.
      };

      /*!
       * \brief A decoded triangulated irregular network: a collection of triangle patches with measures (type code 2016).
       */
      struct WKBTINM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbTINM; //!< The code wkbType holds in a WKBTINM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of patches.
        WKBPolygonM *polygons; //!< The patches; each holds the type code its own header gave.
      };

      /*!
       * \brief A decoded triangulated irregular network: a collection of triangle patches with z-coordinates and measures (type code 3016).
       */
      struct WKBTINZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbTINZM; //!< The code wkbType holds in a WKBTINZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of patches.
        WKBPolygonZM *polygons; //!< The patches; each holds the type code its own header gave.
      };

      // -- MultiPoint --------------------------------------------------------

      /*!
       * \brief A decoded multi-point collection (type code 4).
       */
      struct WKBMultiPoint
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiPoint; //!< The code wkbType holds in a WKBMultiPoint.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPoints; //!< Number of points.
        WKBPoint *points; //!< The points.
      };

      /*!
       * \brief A decoded multi-point collection with z-coordinates (type code 1004).
       */
      struct WKBMultiPointZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiPointZ; //!< The code wkbType holds in a WKBMultiPointZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPoints; //!< Number of points.
        WKBPointZ *points; //!< The points.
      };

      /*!
       * \brief A decoded multi-point collection with measures (type code 2004).
       */
      struct WKBMultiPointM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiPointM; //!< The code wkbType holds in a WKBMultiPointM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPoints; //!< Number of points.
        WKBPointM *points; //!< The points.
      };

      /*!
       * \brief A decoded multi-point collection with z-coordinates and measures (type code 3004).
       */
      struct WKBMultiPointZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiPointZM; //!< The code wkbType holds in a WKBMultiPointZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPoints; //!< Number of points.
        WKBPointZM *points; //!< The points.
      };

      // -- MultiLineString ---------------------------------------------------

      /*!
       * \brief A decoded multi-line-string collection (type code 5).
       */
      struct WKBMultiLineString
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiLineString; //!< The code wkbType holds in a WKBMultiLineString.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numLineStrings; //!< Number of line strings.
        WKBLineString *lineStrings; //!< The line strings.
      };

      /*!
       * \brief A decoded multi-line-string collection with z-coordinates (type code 1005).
       */
      struct WKBMultiLineStringZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiLineStringZ; //!< The code wkbType holds in a WKBMultiLineStringZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numLineStrings; //!< Number of line strings.
        WKBLineStringZ *lineStrings; //!< The line strings.
      };

      /*!
       * \brief A decoded multi-line-string collection with measures (type code 2005).
       */
      struct WKBMultiLineStringM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiLineStringM; //!< The code wkbType holds in a WKBMultiLineStringM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numLineStrings; //!< Number of line strings.
        WKBLineStringM *lineStrings; //!< The line strings.
      };

      /*!
       * \brief A decoded multi-line-string collection with z-coordinates and measures (type code 3005).
       */
      struct WKBMultiLineStringZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiLineStringZM; //!< The code wkbType holds in a WKBMultiLineStringZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numLineStrings; //!< Number of line strings.
        WKBLineStringZM *lineStrings; //!< The line strings.
      };

      // -- MultiPolygon ------------------------------------------------------

      /*!
       * \brief A decoded multi-polygon collection (type code 6).
       */
      struct WKBMultiPolygon
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiPolygon; //!< The code wkbType holds in a WKBMultiPolygon.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of polygons.
        WKBPolygon *polygons; //!< The polygons.
      };

      /*!
       * \brief A decoded multi-polygon collection with z-coordinates (type code 1006).
       */
      struct WKBMultiPolygonZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiPolygonZ; //!< The code wkbType holds in a WKBMultiPolygonZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of polygons.
        WKBPolygonZ *polygons; //!< The polygons.
      };

      /*!
       * \brief A decoded multi-polygon collection with measures (type code 2006).
       */
      struct WKBMultiPolygonM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiPolygonM; //!< The code wkbType holds in a WKBMultiPolygonM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of polygons.
        WKBPolygonM *polygons; //!< The polygons.
      };

      /*!
       * \brief A decoded multi-polygon collection with z-coordinates and measures (type code 3006).
       */
      struct WKBMultiPolygonZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbMultiPolygonZM; //!< The code wkbType holds in a WKBMultiPolygonZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numPolygons; //!< Number of polygons.
        WKBPolygonZM *polygons; //!< The polygons.
      };

      // -- GeometryCollection ------------------------------------------------

      /*!
       * \brief A decoded heterogeneous geometry collection (type code 7).
       */
      struct WKBGeometryCollection
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbGeometryCollection; //!< The code wkbType holds in a WKBGeometryCollection.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numGeometries; //!< Number of geometries.
        WKBGeometry *geometries; //!< The geometries, of any type; read each one's type from its header member.
      };

      /*!
       * \brief A decoded heterogeneous geometry collection with z-coordinates (type code 1007).
       */
      struct WKBGeometryCollectionZ
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbGeometryCollectionZ; //!< The code wkbType holds in a WKBGeometryCollectionZ.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numGeometries; //!< Number of geometries.
        WKBGeometryZ *geometries; //!< The geometries, of any type; read each one's type from its header member.
      };

      /*!
       * \brief A decoded heterogeneous geometry collection with measures (type code 2007).
       */
      struct WKBGeometryCollectionM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbGeometryCollectionM; //!< The code wkbType holds in a WKBGeometryCollectionM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numGeometries; //!< Number of geometries.
        WKBGeometryM *geometries; //!< The geometries, of any type; read each one's type from its header member.
      };

      /*!
       * \brief A decoded heterogeneous geometry collection with z-coordinates and measures (type code 3007).
       */
      struct WKBGeometryCollectionZM
      {
        static constexpr WKBGeometryType typeCode = WKBGeometryType::wkbGeometryCollectionZM; //!< The code wkbType holds in a WKBGeometryCollectionZM.
        WKBByteOrder byteOrder;  //!< Byte order of the stream.
        WKBGeometryType wkbType; //!< The geometry's type code: typeCode.
        uint32_t numGeometries; //!< Number of geometries.
        WKBGeometryZM *geometries; //!< The geometries, of any type; read each one's type from its header member.
      };

      // -- Any geometry --------------------------------------------------------

      /*!
       * \brief Any decoded 2D geometry: the element of a WKBGeometryCollection.
       * \details Every member begins with the fields of WKBHeader, so \c header.wkbType may be
       * read whichever member was written; it says which member holds the geometry.
       */
      union WKBGeometry
      {
        WKBHeader header; //!< The byte order and type code common to every member.
        WKBPoint point;
        WKBLineString linestring;
        WKBPolygon polygon;
        WKBTriangle triangle;
        WKBPolyhedralSurface polyhedralsurface;
        WKBTIN tin;
        WKBMultiPoint mpoint;
        WKBMultiLineString mlinestring;
        WKBMultiPolygon mpolygon;
        WKBGeometryCollection collection;
      };

      /*!
       * \brief Any decoded 3D (Z) geometry: the element of a WKBGeometryCollectionZ.
       * \details Every member begins with the fields of WKBHeader, so \c header.wkbType may be
       * read whichever member was written; it says which member holds the geometry.
       */
      union WKBGeometryZ
      {
        WKBHeader header; //!< The byte order and type code common to every member.
        WKBPointZ pointz;
        WKBLineStringZ linestringz;
        WKBPolygonZ polygonz;
        WKBTriangleZ trianglez;
        WKBPolyhedralSurfaceZ polyhedralsurfacez;
        WKBTINZ tinz;
        WKBMultiPointZ mpointz;
        WKBMultiLineStringZ mlinestringz;
        WKBMultiPolygonZ mpolygonz;
        WKBGeometryCollectionZ collectionz;
      };

      /*!
       * \brief Any decoded 2D with measure (M) geometry: the element of a WKBGeometryCollectionM.
       * \details Every member begins with the fields of WKBHeader, so \c header.wkbType may be
       * read whichever member was written; it says which member holds the geometry.
       */
      union WKBGeometryM
      {
        WKBHeader header; //!< The byte order and type code common to every member.
        WKBPointM pointm;
        WKBLineStringM linestringm;
        WKBPolygonM polygonm;
        WKBTriangleM trianglem;
        WKBPolyhedralSurfaceM polyhedralsurfacem;
        WKBTINM tinm;
        WKBMultiPointM mpointm;
        WKBMultiLineStringM mlinestringm;
        WKBMultiPolygonM mpolygonm;
        WKBGeometryCollectionM collectionm;
      };

      /*!
       * \brief Any decoded 3D with measure (ZM) geometry: the element of a WKBGeometryCollectionZM.
       * \details Every member begins with the fields of WKBHeader, so \c header.wkbType may be
       * read whichever member was written; it says which member holds the geometry.
       */
      union WKBGeometryZM
      {
        WKBHeader header; //!< The byte order and type code common to every member.
        WKBPointZM pointzm;
        WKBLineStringZM linestringzm;
        WKBPolygonZM polygonzm;
        WKBTriangleZM trianglezm;
        WKBPolyhedralSurfaceZM polyhedralsurfacezm;
        WKBTINZM tinzm;
        WKBMultiPointZM mpointzm;
        WKBMultiLineStringZM mlinestringzm;
        WKBMultiPolygonZM mpolygonzm;
        WKBGeometryCollectionZM collectionzm;
      };

      // ======================================================================
      // Structure-of-Arrays (SoA) coordinate buffers for cache-efficient bulk processing.
      // These provide non-owning views into contiguous coordinate component arrays,
      // enabling SIMD-friendly iteration over individual coordinate dimensions.
      // ======================================================================

      /*!
       * \brief Non-owning SoA view over 2D coordinate data (x, y stored in separate arrays).
       * \details Enables cache-efficient iteration over individual coordinate components
       * for SIMD and data-oriented processing patterns. The caller is responsible
       * for managing the lifetime and allocation of the underlying arrays.
       */
      struct CoordinateBuffer2D
      {
        double *x;      //!< Pointer to contiguous array of x-coordinates.
        double *y;      //!< Pointer to contiguous array of y-coordinates.
        uint32_t count; //!< Number of coordinate tuples.
      };

      /*!
       * \brief Non-owning SoA view over 3D coordinate data (x, y, z stored in separate arrays).
       */
      struct CoordinateBuffer3D
      {
        double *x;      //!< Pointer to contiguous array of x-coordinates.
        double *y;      //!< Pointer to contiguous array of y-coordinates.
        double *z;      //!< Pointer to contiguous array of z-coordinates.
        uint32_t count; //!< Number of coordinate tuples.
      };

      /*!
       * \brief Non-owning SoA view over 2D+M coordinate data (x, y, m stored in separate arrays).
       */
      struct CoordinateBufferM
      {
        double *x;      //!< Pointer to contiguous array of x-coordinates.
        double *y;      //!< Pointer to contiguous array of y-coordinates.
        double *m;      //!< Pointer to contiguous array of measure values.
        uint32_t count; //!< Number of coordinate tuples.
      };

      /*!
       * \brief Non-owning SoA view over 3D+M coordinate data (x, y, z, m stored in separate arrays).
       */
      struct CoordinateBuffer3DM
      {
        double *x;      //!< Pointer to contiguous array of x-coordinates.
        double *y;      //!< Pointer to contiguous array of y-coordinates.
        double *z;      //!< Pointer to contiguous array of z-coordinates.
        double *m;      //!< Pointer to contiguous array of measure values.
        uint32_t count; //!< Number of coordinate tuples.
      };

      // ======================================================================
      // The byte stream
      // ======================================================================

      /*!
       * \brief Size in bytes of the header of every WKB geometry in a stream: one byte of
       * byte order and four of type code.
       */
      inline constexpr std::size_t WKBHeaderSize = 5;

      // ======================================================================
      // Compile-time type property assertions
      // ======================================================================

      static_assert(std::is_trivially_copyable_v<Point>, "Point must be trivially copyable");
      static_assert(std::is_trivially_copyable_v<PointZ>, "PointZ must be trivially copyable");
      static_assert(std::is_trivially_copyable_v<PointM>, "PointM must be trivially copyable");
      static_assert(std::is_trivially_copyable_v<PointZM>, "PointZM must be trivially copyable");
      static_assert(std::is_trivially_copyable_v<LinearRing>, "LinearRing must be trivially copyable");
      static_assert(std::is_trivially_copyable_v<CoordinateBuffer2D>, "CoordinateBuffer2D must be trivially copyable");
      static_assert(std::is_trivially_copyable_v<CoordinateBuffer3D>, "CoordinateBuffer3D must be trivially copyable");
      static_assert(std::is_trivially_copyable_v<CoordinateBuffer3DM>, "CoordinateBuffer3DM must be trivially copyable");

      static_assert(std::is_standard_layout_v<Point>, "Point must be standard layout");
      static_assert(std::is_standard_layout_v<PointZ>, "PointZ must be standard layout");
      static_assert(std::is_standard_layout_v<PointM>, "PointM must be standard layout");
      static_assert(std::is_standard_layout_v<PointZM>, "PointZM must be standard layout");
      static_assert(std::is_standard_layout_v<CoordinateBuffer2D>, "CoordinateBuffer2D must be standard layout");
      static_assert(std::is_standard_layout_v<CoordinateBuffer3D>, "CoordinateBuffer3D must be standard layout");
      static_assert(std::is_standard_layout_v<CoordinateBuffer3DM>, "CoordinateBuffer3DM must be standard layout");

      static_assert(sizeof(Point) == 2 * sizeof(double), "Point must have no padding");
      static_assert(sizeof(PointZ) == 3 * sizeof(double), "PointZ must have no padding");
      static_assert(sizeof(PointM) == 3 * sizeof(double), "PointM must have no padding");
      static_assert(sizeof(PointZM) == 4 * sizeof(double), "PointZM must have no padding");

      namespace detail
      {
        //! Whether a decoded geometry is plain data that begins with the fields of WKBHeader.
        template <typename Geometry>
        inline constexpr bool beginsWithHeader =
            std::is_standard_layout_v<Geometry> && std::is_trivial_v<Geometry> &&
            std::is_same_v<decltype(Geometry::byteOrder), WKBByteOrder> &&
            std::is_same_v<decltype(Geometry::wkbType), WKBGeometryType> &&
            offsetof(Geometry, byteOrder) == offsetof(WKBHeader, byteOrder) &&
            offsetof(Geometry, wkbType) == offsetof(WKBHeader, wkbType);

        template <typename... Geometries>
        inline constexpr bool allBeginWithHeader = (beginsWithHeader<Geometries> && ...);
      } // namespace detail

      // What makes WKBGeometry::header readable whichever member was written.
      static_assert(detail::allBeginWithHeader<
                        WKBPoint, WKBPointZ, WKBPointM, WKBPointZM,
                        WKBLineString, WKBLineStringZ, WKBLineStringM, WKBLineStringZM,
                        WKBPolygon, WKBPolygonZ, WKBPolygonM, WKBPolygonZM,
                        WKBTriangle, WKBTriangleZ, WKBTriangleM, WKBTriangleZM,
                        WKBPolyhedralSurface, WKBPolyhedralSurfaceZ, WKBPolyhedralSurfaceM, WKBPolyhedralSurfaceZM,
                        WKBTIN, WKBTINZ, WKBTINM, WKBTINZM,
                        WKBMultiPoint, WKBMultiPointZ, WKBMultiPointM, WKBMultiPointZM,
                        WKBMultiLineString, WKBMultiLineStringZ, WKBMultiLineStringM, WKBMultiLineStringZM,
                        WKBMultiPolygon, WKBMultiPolygonZ, WKBMultiPolygonM, WKBMultiPolygonZM,
                        WKBGeometryCollection, WKBGeometryCollectionZ, WKBGeometryCollectionM, WKBGeometryCollectionZM>,
                    "every decoded geometry must begin with the fields of WKBHeader");
      static_assert(std::is_trivial_v<WKBGeometry> && std::is_trivial_v<WKBGeometryZ> &&
                        std::is_trivial_v<WKBGeometryM> && std::is_trivial_v<WKBGeometryZM>,
                    "the geometry unions must be plain data");

    } // namespace WKB
  } // namespace Spatial
} // namespace HydroCouple

#endif // HYDROCOUPLESPATIALWKB_H
