/*!
 * \file test_spatial_wkb.cpp
 * \brief Tests for the WKB type codes and decoded structures (hydrocouplespatialwkb.h),
 *        reading and writing the byte stream (hydrocouplehelpers.h), and the SoA
 *        coordinate buffers.
 *
 * The reference streams were written by GEOS 3.13.1 (through Shapely 2.1.1,
 * to_wkb(..., flavor="iso")), not by this header, so reading them and writing the same
 * bytes checks the readers and writers against another implementation of the standard.
 */

#include <gtest/gtest.h>

#include "hydrocouplehelpers.h"
#include "hydrocouplespatial.h"
#include "hydrocouplespatialwkb.h"

#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

using namespace HydroCouple::Spatial::WKB;
using namespace HydroCouple::Helpers; // the wkb... functions

namespace
{

using Bytes = std::vector<unsigned char>;

/// The bytes a string of hexadecimal digits spells.
Bytes fromHex(const std::string &hex)
{
    auto digit = [](char c) -> unsigned {
        return c <= '9' ? static_cast<unsigned>(c - '0') : static_cast<unsigned>(c - 'A' + 10);
    };
    Bytes bytes;
    bytes.reserve(hex.size() / 2);
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2)
        bytes.push_back(static_cast<unsigned char>(digit(hex[i]) * 16 + digit(hex[i + 1])));
    return bytes;
}

// GEOS 3.13.1, ISO flavor. The comment is the WKT of the geometry.
const char *const kPointNDR = // POINT (1 2), little endian, 21 bytes
    "0101000000000000000000F03F0000000000000040";
const char *const kPointXDR = // POINT (1 2), big endian, 21 bytes
    "00000000013FF00000000000004000000000000000";
const char *const kLineStringZNDR = // LINESTRING Z (1 2 3, 4 5 6), little endian, 57 bytes
    "01EA03000002000000000000000000F03F00000000000000400000000000000840000000000000104000000000000014"
    "400000000000001840";
const char *const kPolygonXDR = // POLYGON ((0 0, 4 0, 4 4, 0 4, 0 0), (1 1, 2 1, 2 2, 1 1)), big endian, 161 bytes
    "000000000300000002000000050000000000000000000000000000000040100000000000000000000000000000401000"
    "000000000040100000000000000000000000000000401000000000000000000000000000000000000000000000000000"
    "043FF00000000000003FF000000000000040000000000000003FF0000000000000400000000000000040000000000000"
    "003FF00000000000003FF0000000000000";
const char *const kPointZMNDR = // POINT ZM (1.5 -2.25 3 4), little endian, 37 bytes
    "01B90B0000000000000000F83F00000000000002C000000000000008400000000000001040";
const char *const kPointMXDR = // POINT M (1 2 7), big endian, 29 bytes
    "00000007D13FF00000000000004000000000000000401C000000000000";
const char *const kMultiPointNDR = // MULTIPOINT ((1 2), (3 4)), little endian, 51 bytes
    "0104000000020000000101000000000000000000F03F0000000000000040010100000000000000000008400000000000"
    "001040";
const char *const kCollectionNDR = // GEOMETRYCOLLECTION (POINT (1 2), LINESTRING (0 0, 1 1)), little endian, 71 bytes
    "0107000000020000000101000000000000000000F03F0000000000000040010200000002000000000000000000000000"
    "00000000000000000000000000F03F000000000000F03F";

} // namespace

// ============================================================================
// WKBByteOrder enum class tests
// ============================================================================

TEST(WKBByteOrderTest, Values)
{
    EXPECT_EQ(static_cast<uint8_t>(WKBByteOrder::wkbXDR), 0);
    EXPECT_EQ(static_cast<uint8_t>(WKBByteOrder::wkbNDR), 1);
}

TEST(WKBByteOrderTest, IsEnumClass)
{
    EXPECT_TRUE(std::is_enum_v<WKBByteOrder>);
    // enum class should NOT be implicitly convertible to int
    EXPECT_FALSE((std::is_convertible_v<WKBByteOrder, int>));
}

TEST(WKBByteOrderTest, UnderlyingType)
{
    EXPECT_TRUE((std::is_same_v<std::underlying_type_t<WKBByteOrder>, uint8_t>));
}

// ============================================================================
// WKBGeometryType enum class tests
// ============================================================================

TEST(WKBGeometryTypeTest, IsEnumClass)
{
    EXPECT_TRUE(std::is_enum_v<WKBGeometryType>);
    EXPECT_FALSE((std::is_convertible_v<WKBGeometryType, int>));
}

TEST(WKBGeometryTypeTest, UnderlyingType)
{
    EXPECT_TRUE((std::is_same_v<std::underlying_type_t<WKBGeometryType>, uint32_t>));
}

TEST(WKBGeometryTypeTest, BaseTypeValues)
{
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPoint), 1u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbLineString), 2u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPolygon), 3u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbMultiPoint), 4u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbMultiLineString), 5u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbMultiPolygon), 6u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbGeometryCollection), 7u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPolyhedralSurface), 15u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTIN), 16u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTriangle), 17u);
}

TEST(WKBGeometryTypeTest, ZTypeValues)
{
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPointZ), 1001u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbLineStringZ), 1002u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPolygonZ), 1003u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTriangleZ), 1017u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPolyhedralSurfaceZ), 1015u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTINZ), 1016u);
}

TEST(WKBGeometryTypeTest, MTypeValues)
{
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPointM), 2001u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbLineStringM), 2002u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPolygonM), 2003u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTriangleM), 2017u);
}

TEST(WKBGeometryTypeTest, ZMTypeValues)
{
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPointZM), 3001u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbLineStringZM), 3002u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbPolygonZM), 3003u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTriangleZM), 3017u);
}

TEST(WKBGeometryTypeTest, TINCodesAreSpelledAlike)
{
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTIN), 16u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTINZ), 1016u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTINM), 2016u);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryType::wkbTINZM), 3016u);
}

// The codes are the ones IGeometry::geometryType() reports for the same geometry.
#define HC_SAME_CODE(name)                                                                       \
    static_assert(static_cast<uint32_t>(WKBGeometryType::wkb##name) ==                           \
                      static_cast<uint32_t>(HydroCouple::Spatial::IGeometry::GeometryType::name), \
                  "WKBGeometryType::wkb" #name " differs from IGeometry::GeometryType::" #name)
#define HC_SAME_CODES(base) \
    HC_SAME_CODE(base);     \
    HC_SAME_CODE(base##Z);  \
    HC_SAME_CODE(base##M);  \
    HC_SAME_CODE(base##ZM)
HC_SAME_CODES(Point);
HC_SAME_CODES(LineString);
HC_SAME_CODES(Polygon);
HC_SAME_CODES(Triangle);
HC_SAME_CODES(MultiPoint);
HC_SAME_CODES(MultiLineString);
HC_SAME_CODES(MultiPolygon);
HC_SAME_CODES(GeometryCollection);
HC_SAME_CODES(PolyhedralSurface);
HC_SAME_CODES(TIN);
#undef HC_SAME_CODES
#undef HC_SAME_CODE

TEST(WKBGeometryTypeTest, CodeHelpers)
{
    static_assert(wkbBaseType(WKBGeometryType::wkbPolygonZM) == 3u);
    static_assert(wkbCoordinateDimension(WKBGeometryType::wkbPoint) == 2u);
    static_assert(wkbCoordinateDimension(WKBGeometryType::wkbPointZM) == 4u);

    EXPECT_EQ(wkbBaseType(WKBGeometryType::wkbTriangleM), 17u);
    EXPECT_FALSE(wkbHasZ(WKBGeometryType::wkbLineString));
    EXPECT_FALSE(wkbHasM(WKBGeometryType::wkbLineString));
    EXPECT_TRUE(wkbHasZ(WKBGeometryType::wkbLineStringZ));
    EXPECT_FALSE(wkbHasM(WKBGeometryType::wkbLineStringZ));
    EXPECT_FALSE(wkbHasZ(WKBGeometryType::wkbLineStringM));
    EXPECT_TRUE(wkbHasM(WKBGeometryType::wkbLineStringM));
    EXPECT_TRUE(wkbHasZ(WKBGeometryType::wkbLineStringZM));
    EXPECT_TRUE(wkbHasM(WKBGeometryType::wkbLineStringZM));
    EXPECT_EQ(wkbCoordinateDimension(WKBGeometryType::wkbTINZ), 3u);
    EXPECT_EQ(wkbCoordinateDimension(WKBGeometryType::wkbTINM), 3u);
}

TEST(WKBGeometryTypeTest, OnlyTheListedCodesAreValid)
{
    int valid = 0;
    for (uint32_t code = 0; code < 5000; ++code)
        valid += wkbIsValidType(static_cast<WKBGeometryType>(code)) ? 1 : 0;
    EXPECT_EQ(valid, 40); // ten geometry types, each plain, Z, M and ZM

    EXPECT_TRUE(wkbIsValidType(WKBGeometryType::wkbPoint));
    EXPECT_TRUE(wkbIsValidType(WKBGeometryType::wkbTINZM));
    EXPECT_FALSE(wkbIsValidType(static_cast<WKBGeometryType>(0)));    // abstract Geometry
    EXPECT_FALSE(wkbIsValidType(static_cast<WKBGeometryType>(8)));    // CircularString
    EXPECT_FALSE(wkbIsValidType(static_cast<WKBGeometryType>(1014))); // SurfaceZ
    EXPECT_FALSE(wkbIsValidType(static_cast<WKBGeometryType>(4001)));
    // PostGIS EWKB: a point with an SRID, and a point with Z.
    EXPECT_FALSE(wkbIsValidType(static_cast<WKBGeometryType>(0x20000001u)));
    EXPECT_FALSE(wkbIsValidType(static_cast<WKBGeometryType>(0x80000001u)));
}

// ============================================================================
// Point struct type property tests
// ============================================================================

TEST(PointTest, Layout)
{
    EXPECT_EQ(sizeof(Point), 2 * sizeof(double));
    EXPECT_TRUE(std::is_trivially_copyable_v<Point>);
    EXPECT_TRUE(std::is_standard_layout_v<Point>);
    EXPECT_TRUE(std::is_trivially_default_constructible_v<Point>);
}

TEST(PointZTest, Layout)
{
    EXPECT_EQ(sizeof(PointZ), 3 * sizeof(double));
    EXPECT_TRUE(std::is_trivially_copyable_v<PointZ>);
    EXPECT_TRUE(std::is_standard_layout_v<PointZ>);
}

TEST(PointMTest, Layout)
{
    EXPECT_EQ(sizeof(PointM), 3 * sizeof(double));
    EXPECT_TRUE(std::is_trivially_copyable_v<PointM>);
    EXPECT_TRUE(std::is_standard_layout_v<PointM>);
}

TEST(PointZMTest, Layout)
{
    EXPECT_EQ(sizeof(PointZM), 4 * sizeof(double));
    EXPECT_TRUE(std::is_trivially_copyable_v<PointZM>);
    EXPECT_TRUE(std::is_standard_layout_v<PointZM>);
}

TEST(PointTest, FieldAccess)
{
    Point p{1.0, 2.0};
    EXPECT_DOUBLE_EQ(p.x, 1.0);
    EXPECT_DOUBLE_EQ(p.y, 2.0);
}

TEST(PointZTest, FieldAccess)
{
    PointZ p{1.0, 2.0, 3.0};
    EXPECT_DOUBLE_EQ(p.x, 1.0);
    EXPECT_DOUBLE_EQ(p.y, 2.0);
    EXPECT_DOUBLE_EQ(p.z, 3.0);
}

TEST(PointZMTest, FieldAccess)
{
    PointZM p{1.0, 2.0, 3.0, 4.0};
    EXPECT_DOUBLE_EQ(p.x, 1.0);
    EXPECT_DOUBLE_EQ(p.y, 2.0);
    EXPECT_DOUBLE_EQ(p.z, 3.0);
    EXPECT_DOUBLE_EQ(p.m, 4.0);
}

TEST(PointTest, ContiguousArrayLayout)
{
    // Verify Point arrays can be treated as contiguous double arrays (AoS pattern)
    Point points[3] = {{1.0, 2.0}, {3.0, 4.0}, {5.0, 6.0}};
    const double *raw = reinterpret_cast<const double *>(points);
    EXPECT_DOUBLE_EQ(raw[0], 1.0); // points[0].x
    EXPECT_DOUBLE_EQ(raw[1], 2.0); // points[0].y
    EXPECT_DOUBLE_EQ(raw[2], 3.0); // points[1].x
    EXPECT_DOUBLE_EQ(raw[3], 4.0); // points[1].y
    EXPECT_DOUBLE_EQ(raw[4], 5.0); // points[2].x
    EXPECT_DOUBLE_EQ(raw[5], 6.0); // points[2].y
}

// ============================================================================
// LinearRing struct tests
// ============================================================================

TEST(LinearRingTest, TypeProperties)
{
    EXPECT_TRUE(std::is_trivially_copyable_v<LinearRing>);
    EXPECT_TRUE(std::is_standard_layout_v<LinearRing>);
}

TEST(LinearRingTest, FieldAccess)
{
    Point pts[3] = {{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}};
    LinearRing ring{3, pts};
    EXPECT_EQ(ring.numPoints, 3u);
    EXPECT_DOUBLE_EQ(ring.points[0].x, 0.0);
    EXPECT_DOUBLE_EQ(ring.points[1].x, 1.0);
    EXPECT_DOUBLE_EQ(ring.points[2].y, 1.0);
}

// ============================================================================
// Decoded structures: type codes
// ============================================================================

TEST(WKBTypeCodeTest, PointTypes)
{
    EXPECT_EQ(WKBPoint::typeCode, WKBGeometryType::wkbPoint);
    EXPECT_EQ(static_cast<uint32_t>(WKBPoint::typeCode), 1u);
    EXPECT_EQ(WKBPointZ::typeCode, WKBGeometryType::wkbPointZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBPointZ::typeCode), 1001u);
    EXPECT_EQ(WKBPointM::typeCode, WKBGeometryType::wkbPointM);
    EXPECT_EQ(static_cast<uint32_t>(WKBPointM::typeCode), 2001u);
    EXPECT_EQ(WKBPointZM::typeCode, WKBGeometryType::wkbPointZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBPointZM::typeCode), 3001u);
}

TEST(WKBTypeCodeTest, LineStringTypes)
{
    EXPECT_EQ(WKBLineString::typeCode, WKBGeometryType::wkbLineString);
    EXPECT_EQ(static_cast<uint32_t>(WKBLineString::typeCode), 2u);
    EXPECT_EQ(WKBLineStringZ::typeCode, WKBGeometryType::wkbLineStringZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBLineStringZ::typeCode), 1002u);
    EXPECT_EQ(WKBLineStringM::typeCode, WKBGeometryType::wkbLineStringM);
    EXPECT_EQ(static_cast<uint32_t>(WKBLineStringM::typeCode), 2002u);
    EXPECT_EQ(WKBLineStringZM::typeCode, WKBGeometryType::wkbLineStringZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBLineStringZM::typeCode), 3002u);
}

TEST(WKBTypeCodeTest, PolygonTypes)
{
    EXPECT_EQ(WKBPolygon::typeCode, WKBGeometryType::wkbPolygon);
    EXPECT_EQ(static_cast<uint32_t>(WKBPolygon::typeCode), 3u);
    EXPECT_EQ(WKBPolygonZ::typeCode, WKBGeometryType::wkbPolygonZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBPolygonZ::typeCode), 1003u);
    EXPECT_EQ(WKBPolygonM::typeCode, WKBGeometryType::wkbPolygonM);
    EXPECT_EQ(static_cast<uint32_t>(WKBPolygonM::typeCode), 2003u);
    EXPECT_EQ(WKBPolygonZM::typeCode, WKBGeometryType::wkbPolygonZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBPolygonZM::typeCode), 3003u);
}

TEST(WKBTypeCodeTest, TriangleTypes)
{
    EXPECT_EQ(WKBTriangle::typeCode, WKBGeometryType::wkbTriangle);
    EXPECT_EQ(static_cast<uint32_t>(WKBTriangle::typeCode), 17u);
    EXPECT_EQ(WKBTriangleZ::typeCode, WKBGeometryType::wkbTriangleZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBTriangleZ::typeCode), 1017u);
    EXPECT_EQ(WKBTriangleM::typeCode, WKBGeometryType::wkbTriangleM);
    EXPECT_EQ(static_cast<uint32_t>(WKBTriangleM::typeCode), 2017u);
    EXPECT_EQ(WKBTriangleZM::typeCode, WKBGeometryType::wkbTriangleZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBTriangleZM::typeCode), 3017u);
}

TEST(WKBTypeCodeTest, PolyhedralSurfaceTypes)
{
    EXPECT_EQ(WKBPolyhedralSurface::typeCode, WKBGeometryType::wkbPolyhedralSurface);
    EXPECT_EQ(static_cast<uint32_t>(WKBPolyhedralSurface::typeCode), 15u);
    EXPECT_EQ(WKBPolyhedralSurfaceZ::typeCode, WKBGeometryType::wkbPolyhedralSurfaceZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBPolyhedralSurfaceZ::typeCode), 1015u);
    EXPECT_EQ(WKBPolyhedralSurfaceM::typeCode, WKBGeometryType::wkbPolyhedralSurfaceM);
    EXPECT_EQ(static_cast<uint32_t>(WKBPolyhedralSurfaceM::typeCode), 2015u);
    EXPECT_EQ(WKBPolyhedralSurfaceZM::typeCode, WKBGeometryType::wkbPolyhedralSurfaceZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBPolyhedralSurfaceZM::typeCode), 3015u);
}

TEST(WKBTypeCodeTest, TINTypes)
{
    EXPECT_EQ(WKBTIN::typeCode, WKBGeometryType::wkbTIN);
    EXPECT_EQ(static_cast<uint32_t>(WKBTIN::typeCode), 16u);
    EXPECT_EQ(WKBTINZ::typeCode, WKBGeometryType::wkbTINZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBTINZ::typeCode), 1016u);
    EXPECT_EQ(WKBTINM::typeCode, WKBGeometryType::wkbTINM);
    EXPECT_EQ(static_cast<uint32_t>(WKBTINM::typeCode), 2016u);
    EXPECT_EQ(WKBTINZM::typeCode, WKBGeometryType::wkbTINZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBTINZM::typeCode), 3016u);
}

TEST(WKBTypeCodeTest, MultiPointTypes)
{
    EXPECT_EQ(WKBMultiPoint::typeCode, WKBGeometryType::wkbMultiPoint);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiPoint::typeCode), 4u);
    EXPECT_EQ(WKBMultiPointZ::typeCode, WKBGeometryType::wkbMultiPointZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiPointZ::typeCode), 1004u);
    EXPECT_EQ(WKBMultiPointM::typeCode, WKBGeometryType::wkbMultiPointM);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiPointM::typeCode), 2004u);
    EXPECT_EQ(WKBMultiPointZM::typeCode, WKBGeometryType::wkbMultiPointZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiPointZM::typeCode), 3004u);
}

TEST(WKBTypeCodeTest, MultiLineStringTypes)
{
    EXPECT_EQ(WKBMultiLineString::typeCode, WKBGeometryType::wkbMultiLineString);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiLineString::typeCode), 5u);
    EXPECT_EQ(WKBMultiLineStringZ::typeCode, WKBGeometryType::wkbMultiLineStringZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiLineStringZ::typeCode), 1005u);
    EXPECT_EQ(WKBMultiLineStringM::typeCode, WKBGeometryType::wkbMultiLineStringM);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiLineStringM::typeCode), 2005u);
    EXPECT_EQ(WKBMultiLineStringZM::typeCode, WKBGeometryType::wkbMultiLineStringZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiLineStringZM::typeCode), 3005u);
}

TEST(WKBTypeCodeTest, MultiPolygonTypes)
{
    EXPECT_EQ(WKBMultiPolygon::typeCode, WKBGeometryType::wkbMultiPolygon);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiPolygon::typeCode), 6u);
    EXPECT_EQ(WKBMultiPolygonZ::typeCode, WKBGeometryType::wkbMultiPolygonZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiPolygonZ::typeCode), 1006u);
    EXPECT_EQ(WKBMultiPolygonM::typeCode, WKBGeometryType::wkbMultiPolygonM);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiPolygonM::typeCode), 2006u);
    EXPECT_EQ(WKBMultiPolygonZM::typeCode, WKBGeometryType::wkbMultiPolygonZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBMultiPolygonZM::typeCode), 3006u);
}

TEST(WKBTypeCodeTest, GeometryCollectionTypes)
{
    EXPECT_EQ(WKBGeometryCollection::typeCode, WKBGeometryType::wkbGeometryCollection);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryCollection::typeCode), 7u);
    EXPECT_EQ(WKBGeometryCollectionZ::typeCode, WKBGeometryType::wkbGeometryCollectionZ);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryCollectionZ::typeCode), 1007u);
    EXPECT_EQ(WKBGeometryCollectionM::typeCode, WKBGeometryType::wkbGeometryCollectionM);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryCollectionM::typeCode), 2007u);
    EXPECT_EQ(WKBGeometryCollectionZM::typeCode, WKBGeometryType::wkbGeometryCollectionZM);
    EXPECT_EQ(static_cast<uint32_t>(WKBGeometryCollectionZM::typeCode), 3007u);
}

TEST(WKBTypeCodeTest, TypeCodesAreConstexpr)
{
    constexpr WKBGeometryType pt = WKBPoint::typeCode;
    constexpr WKBGeometryType ls = WKBLineString::typeCode;
    constexpr WKBGeometryType pg = WKBPolygon::typeCode;
    EXPECT_EQ(pt, WKBGeometryType::wkbPoint);
    EXPECT_EQ(ls, WKBGeometryType::wkbLineString);
    EXPECT_EQ(pg, WKBGeometryType::wkbPolygon);
}

// ============================================================================
// Decoded structures: data access
// ============================================================================

TEST(WKBPointTest, DataAccess)
{
    WKBPoint wkb{WKBByteOrder::wkbNDR, WKBPoint::typeCode, {1.5, 2.5}};

    EXPECT_EQ(wkb.byteOrder, WKBByteOrder::wkbNDR);
    EXPECT_EQ(wkb.wkbType, WKBGeometryType::wkbPoint);
    EXPECT_DOUBLE_EQ(wkb.point.x, 1.5);
    EXPECT_DOUBLE_EQ(wkb.point.y, 2.5);
}

TEST(WKBLineStringTest, DataAccess)
{
    Point pts[2] = {{0.0, 0.0}, {1.0, 1.0}};
    WKBLineString wkb;
    wkb.byteOrder = WKBByteOrder::wkbXDR;
    wkb.wkbType = WKBLineString::typeCode;
    wkb.numPoints = 2;
    wkb.points = pts;

    EXPECT_EQ(wkb.byteOrder, WKBByteOrder::wkbXDR);
    EXPECT_EQ(wkb.wkbType, WKBGeometryType::wkbLineString);
    EXPECT_EQ(wkb.numPoints, 2u);
    EXPECT_DOUBLE_EQ(wkb.points[0].x, 0.0);
    EXPECT_DOUBLE_EQ(wkb.points[1].y, 1.0);
}

TEST(WKBPolygonTest, DataAccess)
{
    Point pts[4] = {{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}, {0.0, 0.0}};
    LinearRing ring{4, pts};
    WKBPolygon wkb{WKBByteOrder::wkbNDR, WKBPolygon::typeCode, 1, &ring};

    EXPECT_EQ(wkb.numRings, 1u);
    EXPECT_EQ(wkb.rings[0].numPoints, 4u);
    EXPECT_DOUBLE_EQ(wkb.rings[0].points[2].y, 1.0);
}

TEST(WKBCollectionTest, EveryCollectionNamesItsByteOrderAlike)
{
    // These four were spelled byte_order.
    WKBGeometryCollection a{};
    WKBGeometryCollectionZ b{};
    WKBGeometryCollectionM c{};
    WKBGeometryCollectionZM d{};
    a.byteOrder = b.byteOrder = c.byteOrder = d.byteOrder = WKBByteOrder::wkbNDR;
    EXPECT_EQ(a.byteOrder, WKBByteOrder::wkbNDR);
    EXPECT_EQ(d.byteOrder, WKBByteOrder::wkbNDR);
}

TEST(WKBTINTest, APatchKeepsTheCodeItsHeaderGave)
{
    // A TIN's patches are triangles; the patch structure records which code came.
    Point pts[4] = {{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}, {0.0, 0.0}};
    LinearRing ring{4, pts};
    WKBPolygon patch{WKBByteOrder::wkbNDR, WKBGeometryType::wkbTriangle, 1, &ring};
    WKBTIN tin{WKBByteOrder::wkbNDR, WKBTIN::typeCode, 1, &patch};

    EXPECT_EQ(tin.polygons[0].wkbType, WKBGeometryType::wkbTriangle);
    EXPECT_EQ(sizeof(WKBTriangle), sizeof(WKBPolygon));
}

// ============================================================================
// SoA Coordinate Buffer tests
// ============================================================================

TEST(CoordinateBuffer2DTest, TypeProperties)
{
    EXPECT_TRUE(std::is_trivially_copyable_v<CoordinateBuffer2D>);
    EXPECT_TRUE(std::is_standard_layout_v<CoordinateBuffer2D>);
    EXPECT_TRUE(std::is_trivially_default_constructible_v<CoordinateBuffer2D>);
}

TEST(CoordinateBuffer2DTest, SoAAccess)
{
    std::vector<double> xs = {1.0, 2.0, 3.0, 4.0};
    std::vector<double> ys = {5.0, 6.0, 7.0, 8.0};
    CoordinateBuffer2D buf{xs.data(), ys.data(), 4};

    EXPECT_EQ(buf.count, 4u);
    for (uint32_t i = 0; i < buf.count; i++)
    {
        EXPECT_DOUBLE_EQ(buf.x[i], static_cast<double>(i + 1));
        EXPECT_DOUBLE_EQ(buf.y[i], static_cast<double>(i + 5));
    }
}

TEST(CoordinateBuffer3DTest, TypeProperties)
{
    EXPECT_TRUE(std::is_trivially_copyable_v<CoordinateBuffer3D>);
    EXPECT_TRUE(std::is_standard_layout_v<CoordinateBuffer3D>);
}

TEST(CoordinateBuffer3DTest, SoAAccess)
{
    std::vector<double> xs = {1.0, 2.0, 3.0};
    std::vector<double> ys = {4.0, 5.0, 6.0};
    std::vector<double> zs = {7.0, 8.0, 9.0};
    CoordinateBuffer3D buf{xs.data(), ys.data(), zs.data(), 3};

    EXPECT_EQ(buf.count, 3u);
    EXPECT_DOUBLE_EQ(buf.x[0], 1.0);
    EXPECT_DOUBLE_EQ(buf.y[1], 5.0);
    EXPECT_DOUBLE_EQ(buf.z[2], 9.0);
}

TEST(CoordinateBufferMTest, TypeProperties)
{
    EXPECT_TRUE(std::is_trivially_copyable_v<CoordinateBufferM>);
    EXPECT_TRUE(std::is_standard_layout_v<CoordinateBufferM>);
}

TEST(CoordinateBuffer3DMTest, TypeProperties)
{
    EXPECT_TRUE(std::is_trivially_copyable_v<CoordinateBuffer3DM>);
    EXPECT_TRUE(std::is_standard_layout_v<CoordinateBuffer3DM>);
}

TEST(CoordinateBuffer3DMTest, SoAAccess)
{
    std::vector<double> xs = {1.0, 2.0};
    std::vector<double> ys = {3.0, 4.0};
    std::vector<double> zs = {5.0, 6.0};
    std::vector<double> ms = {7.0, 8.0};
    CoordinateBuffer3DM buf{xs.data(), ys.data(), zs.data(), ms.data(), 2};

    EXPECT_EQ(buf.count, 2u);
    EXPECT_DOUBLE_EQ(buf.x[0], 1.0);
    EXPECT_DOUBLE_EQ(buf.y[0], 3.0);
    EXPECT_DOUBLE_EQ(buf.z[0], 5.0);
    EXPECT_DOUBLE_EQ(buf.m[0], 7.0);
    EXPECT_DOUBLE_EQ(buf.x[1], 2.0);
    EXPECT_DOUBLE_EQ(buf.m[1], 8.0);
}

TEST(CoordinateBuffer2DTest, SoAVsAoSIterationPattern)
{
    // Demonstrate that SoA enables per-component iteration
    // which is more cache-friendly than AoS for single-component access
    constexpr uint32_t N = 100;
    std::vector<double> xs(N), ys(N);
    for (uint32_t i = 0; i < N; i++)
    {
        xs[i] = static_cast<double>(i);
        ys[i] = static_cast<double>(i * 2);
    }
    CoordinateBuffer2D buf{xs.data(), ys.data(), N};

    // Sum only x coordinates - this iterates a contiguous double array (cache-friendly)
    double sum_x = 0.0;
    for (uint32_t i = 0; i < buf.count; i++)
    {
        sum_x += buf.x[i];
    }
    EXPECT_DOUBLE_EQ(sum_x, (N - 1) * N / 2.0);

    // Compare: AoS iteration through Point[] would interleave x,y in cache
    std::vector<Point> points(N);
    for (uint32_t i = 0; i < N; i++)
    {
        points[i] = {static_cast<double>(i), static_cast<double>(i * 2)};
    }
    double sum_x_aos = 0.0;
    for (uint32_t i = 0; i < N; i++)
    {
        sum_x_aos += points[i].x;
    }
    EXPECT_DOUBLE_EQ(sum_x, sum_x_aos);
}

// ============================================================================
// WKB Union tests
// ============================================================================

TEST(WKBGeometryUnionTest, PointAccess)
{
    WKBGeometry geom;
    geom.point.byteOrder = WKBByteOrder::wkbNDR;
    geom.point.wkbType = WKBPoint::typeCode;
    geom.point.point = {42.0, 84.0};

    EXPECT_DOUBLE_EQ(geom.point.point.x, 42.0);
    EXPECT_DOUBLE_EQ(geom.point.point.y, 84.0);
}

TEST(WKBGeometryUnionTest, TheHeaderSaysWhichMemberIsHeld)
{
    Point pts[2] = {{0.0, 0.0}, {1.0, 1.0}};
    LinearRing ring{2, pts};

    WKBGeometry geometries[3];
    geometries[0].point = {WKBByteOrder::wkbNDR, WKBPoint::typeCode, {1.0, 2.0}};
    geometries[1].linestring = {WKBByteOrder::wkbXDR, WKBLineString::typeCode, 2, pts};
    geometries[2].polygon = {WKBByteOrder::wkbNDR, WKBPolygon::typeCode, 1, &ring};
    WKBGeometryCollection collection{WKBByteOrder::wkbNDR, WKBGeometryCollection::typeCode, 3, geometries};

    int points = 0, lines = 0, polygons = 0;
    for (uint32_t i = 0; i < collection.numGeometries; ++i)
    {
        const WKBGeometry &geometry = collection.geometries[i];
        switch (geometry.header.wkbType)
        {
        case WKBGeometryType::wkbPoint:
            ++points;
            EXPECT_DOUBLE_EQ(geometry.point.point.y, 2.0);
            break;
        case WKBGeometryType::wkbLineString:
            ++lines;
            EXPECT_EQ(geometry.header.byteOrder, WKBByteOrder::wkbXDR);
            EXPECT_EQ(geometry.linestring.numPoints, 2u);
            break;
        case WKBGeometryType::wkbPolygon:
            ++polygons;
            EXPECT_EQ(geometry.polygon.rings[0].numPoints, 2u);
            break;
        default:
            ADD_FAILURE() << "unexpected type code";
        }
    }
    EXPECT_EQ(points, 1);
    EXPECT_EQ(lines, 1);
    EXPECT_EQ(polygons, 1);
}

TEST(WKBGeometryUnionTest, MemberNamesFollowOnePattern)
{
    // polyhedralsurfacez, -m and -zm were spelled with a capital P.
    WKBGeometryZ z{};
    WKBGeometryM m{};
    WKBGeometryZM zm{};
    z.polyhedralsurfacez.numPolygons = 1;
    m.polyhedralsurfacem.numPolygons = 2;
    zm.polyhedralsurfacezm.numPolygons = 3;
    EXPECT_EQ(z.polyhedralsurfacez.numPolygons, 1u);
    EXPECT_EQ(m.polyhedralsurfacem.numPolygons, 2u);
    EXPECT_EQ(zm.polyhedralsurfacezm.numPolygons, 3u);
}

// ============================================================================
// Reading the byte stream
// ============================================================================

TEST(WKBStreamTest, APointIsTwentyOneBytes)
{
    // The stream is packed; the decoded structure is not, and is never laid over it.
    EXPECT_EQ(WKBHeaderSize, 5u);
    EXPECT_EQ(fromHex(kPointNDR).size(), WKBHeaderSize + 2 * sizeof(double));
    EXPECT_NE(sizeof(WKBPoint), fromHex(kPointNDR).size());
}

TEST(WKBStreamTest, ReadsALittleEndianPoint)
{
    const Bytes bytes = fromHex(kPointNDR);
    std::size_t offset = 0;
    WKBPoint point{};

    ASSERT_TRUE(wkbReadHeader(bytes, offset, point.byteOrder, point.wkbType));
    EXPECT_EQ(offset, WKBHeaderSize);
    EXPECT_EQ(point.byteOrder, WKBByteOrder::wkbNDR);
    EXPECT_EQ(point.wkbType, WKBGeometryType::wkbPoint);
    ASSERT_TRUE(wkbReadPoints(bytes, offset, point.byteOrder, &point.point, 1));
    EXPECT_EQ(offset, bytes.size());
    EXPECT_EQ(point.point.x, 1.0);
    EXPECT_EQ(point.point.y, 2.0);
}

TEST(WKBStreamTest, ReadsABigEndianPoint)
{
    const Bytes bytes = fromHex(kPointXDR);
    std::size_t offset = 0;
    WKBPoint point{};

    ASSERT_TRUE(wkbReadHeader(bytes, offset, point.byteOrder, point.wkbType));
    EXPECT_EQ(point.byteOrder, WKBByteOrder::wkbXDR);
    EXPECT_EQ(point.wkbType, WKBGeometryType::wkbPoint);
    ASSERT_TRUE(wkbReadPoints(bytes, offset, point.byteOrder, &point.point, 1));
    EXPECT_EQ(offset, bytes.size());
    EXPECT_EQ(point.point.x, 1.0);
    EXPECT_EQ(point.point.y, 2.0);
}

TEST(WKBStreamTest, ReadsPointsWithMeasures)
{
    {
        const Bytes bytes = fromHex(kPointZMNDR);
        std::size_t offset = 0;
        WKBPointZM point{};
        ASSERT_TRUE(wkbReadHeader(bytes, offset, point.byteOrder, point.wkbType));
        EXPECT_EQ(point.wkbType, WKBGeometryType::wkbPointZM);
        EXPECT_EQ(wkbCoordinateDimension(point.wkbType), 4u);
        ASSERT_TRUE(wkbReadPoints(bytes, offset, point.byteOrder, &point.point, 1));
        EXPECT_EQ(offset, bytes.size());
        EXPECT_EQ(point.point.x, 1.5);
        EXPECT_EQ(point.point.y, -2.25);
        EXPECT_EQ(point.point.z, 3.0);
        EXPECT_EQ(point.point.m, 4.0);
    }
    {
        const Bytes bytes = fromHex(kPointMXDR);
        std::size_t offset = 0;
        WKBPointM point{};
        ASSERT_TRUE(wkbReadHeader(bytes, offset, point.byteOrder, point.wkbType));
        EXPECT_EQ(point.byteOrder, WKBByteOrder::wkbXDR);
        EXPECT_EQ(point.wkbType, WKBGeometryType::wkbPointM);
        ASSERT_TRUE(wkbReadPoints(bytes, offset, point.byteOrder, &point.point, 1));
        EXPECT_EQ(offset, bytes.size());
        EXPECT_EQ(point.point.x, 1.0);
        EXPECT_EQ(point.point.y, 2.0);
        EXPECT_EQ(point.point.m, 7.0);
    }
}

TEST(WKBStreamTest, ReadsALineStringZ)
{
    const Bytes bytes = fromHex(kLineStringZNDR);
    std::size_t offset = 0;
    WKBLineStringZ line{};

    ASSERT_TRUE(wkbReadHeader(bytes, offset, line.byteOrder, line.wkbType));
    EXPECT_EQ(line.wkbType, WKBGeometryType::wkbLineStringZ);
    ASSERT_TRUE(wkbReadUInt32(bytes, offset, line.byteOrder, line.numPoints));
    ASSERT_EQ(line.numPoints, 2u);
    std::vector<PointZ> points(line.numPoints);
    line.points = points.data();
    ASSERT_TRUE(wkbReadPoints(bytes, offset, line.byteOrder, line.points, line.numPoints));
    EXPECT_EQ(offset, bytes.size());
    EXPECT_EQ(line.points[0].x, 1.0);
    EXPECT_EQ(line.points[0].y, 2.0);
    EXPECT_EQ(line.points[0].z, 3.0);
    EXPECT_EQ(line.points[1].x, 4.0);
    EXPECT_EQ(line.points[1].y, 5.0);
    EXPECT_EQ(line.points[1].z, 6.0);
}

TEST(WKBStreamTest, ReadsAPolygonWithAHole)
{
    const Bytes bytes = fromHex(kPolygonXDR);
    std::size_t offset = 0;
    WKBPolygon polygon{};

    ASSERT_TRUE(wkbReadHeader(bytes, offset, polygon.byteOrder, polygon.wkbType));
    EXPECT_EQ(polygon.byteOrder, WKBByteOrder::wkbXDR);
    EXPECT_EQ(polygon.wkbType, WKBGeometryType::wkbPolygon);
    ASSERT_TRUE(wkbReadUInt32(bytes, offset, polygon.byteOrder, polygon.numRings));
    ASSERT_EQ(polygon.numRings, 2u);

    std::vector<std::vector<Point>> storage(polygon.numRings);
    std::vector<LinearRing> rings(polygon.numRings);
    for (uint32_t r = 0; r < polygon.numRings; ++r)
    {
        ASSERT_TRUE(wkbReadUInt32(bytes, offset, polygon.byteOrder, rings[r].numPoints));
        storage[r].resize(rings[r].numPoints);
        rings[r].points = storage[r].data();
        ASSERT_TRUE(wkbReadPoints(bytes, offset, polygon.byteOrder, rings[r].points, rings[r].numPoints));
    }
    polygon.rings = rings.data();
    EXPECT_EQ(offset, bytes.size());

    ASSERT_EQ(polygon.rings[0].numPoints, 5u);
    ASSERT_EQ(polygon.rings[1].numPoints, 4u);
    const double exterior[5][2] = {{0, 0}, {4, 0}, {4, 4}, {0, 4}, {0, 0}};
    for (int i = 0; i < 5; ++i)
    {
        EXPECT_EQ(polygon.rings[0].points[i].x, exterior[i][0]);
        EXPECT_EQ(polygon.rings[0].points[i].y, exterior[i][1]);
    }
    const double hole[4][2] = {{1, 1}, {2, 1}, {2, 2}, {1, 1}};
    for (int i = 0; i < 4; ++i)
    {
        EXPECT_EQ(polygon.rings[1].points[i].x, hole[i][0]);
        EXPECT_EQ(polygon.rings[1].points[i].y, hole[i][1]);
    }
}

TEST(WKBStreamTest, EveryNestedGeometryHasItsOwnHeader)
{
    const Bytes bytes = fromHex(kMultiPointNDR);
    std::size_t offset = 0;
    WKBMultiPoint multi{};

    ASSERT_TRUE(wkbReadHeader(bytes, offset, multi.byteOrder, multi.wkbType));
    EXPECT_EQ(multi.wkbType, WKBGeometryType::wkbMultiPoint);
    ASSERT_TRUE(wkbReadUInt32(bytes, offset, multi.byteOrder, multi.numPoints));
    ASSERT_EQ(multi.numPoints, 2u);
    std::vector<WKBPoint> points(multi.numPoints);
    for (WKBPoint &point : points)
    {
        ASSERT_TRUE(wkbReadHeader(bytes, offset, point.byteOrder, point.wkbType));
        EXPECT_EQ(point.wkbType, WKBGeometryType::wkbPoint);
        ASSERT_TRUE(wkbReadPoints(bytes, offset, point.byteOrder, &point.point, 1));
    }
    multi.points = points.data();
    EXPECT_EQ(offset, bytes.size());
    EXPECT_EQ(multi.points[0].point.x, 1.0);
    EXPECT_EQ(multi.points[0].point.y, 2.0);
    EXPECT_EQ(multi.points[1].point.x, 3.0);
    EXPECT_EQ(multi.points[1].point.y, 4.0);
}

TEST(WKBStreamTest, ReadsACollectionIntoTheUnion)
{
    const Bytes bytes = fromHex(kCollectionNDR);
    std::size_t offset = 0;
    WKBGeometryCollection collection{};

    ASSERT_TRUE(wkbReadHeader(bytes, offset, collection.byteOrder, collection.wkbType));
    EXPECT_EQ(collection.wkbType, WKBGeometryType::wkbGeometryCollection);
    ASSERT_TRUE(wkbReadUInt32(bytes, offset, collection.byteOrder, collection.numGeometries));
    ASSERT_EQ(collection.numGeometries, 2u);

    std::vector<WKBGeometry> geometries(collection.numGeometries);
    std::vector<Point> linePoints;
    for (WKBGeometry &geometry : geometries)
    {
        WKBHeader header{};
        ASSERT_TRUE(wkbReadHeader(bytes, offset, header.byteOrder, header.wkbType));
        ASSERT_TRUE(wkbIsValidType(header.wkbType));
        if (header.wkbType == WKBGeometryType::wkbPoint)
        {
            geometry.point = {header.byteOrder, header.wkbType, {}};
            ASSERT_TRUE(wkbReadPoints(bytes, offset, header.byteOrder, &geometry.point.point, 1));
        }
        else
        {
            ASSERT_EQ(header.wkbType, WKBGeometryType::wkbLineString);
            geometry.linestring = {header.byteOrder, header.wkbType, 0, nullptr};
            ASSERT_TRUE(wkbReadUInt32(bytes, offset, header.byteOrder, geometry.linestring.numPoints));
            linePoints.resize(geometry.linestring.numPoints);
            geometry.linestring.points = linePoints.data();
            ASSERT_TRUE(wkbReadPoints(bytes, offset, header.byteOrder, geometry.linestring.points,
                                      geometry.linestring.numPoints));
        }
    }
    collection.geometries = geometries.data();
    EXPECT_EQ(offset, bytes.size());

    ASSERT_EQ(collection.geometries[0].header.wkbType, WKBGeometryType::wkbPoint);
    EXPECT_EQ(collection.geometries[0].point.point.x, 1.0);
    EXPECT_EQ(collection.geometries[0].point.point.y, 2.0);
    ASSERT_EQ(collection.geometries[1].header.wkbType, WKBGeometryType::wkbLineString);
    ASSERT_EQ(collection.geometries[1].linestring.numPoints, 2u);
    EXPECT_EQ(collection.geometries[1].linestring.points[1].x, 1.0);
    EXPECT_EQ(collection.geometries[1].linestring.points[1].y, 1.0);
}

TEST(WKBStreamTest, ReadsAtAnyOffset)
{
    // Offsets in a stream are not aligned: a point's coordinates start at byte 5.
    for (std::size_t shift = 0; shift < 8; ++shift)
    {
        Bytes bytes(shift, static_cast<unsigned char>(0xAA));
        const Bytes point = fromHex(kPointXDR);
        bytes.insert(bytes.end(), point.begin(), point.end());

        std::size_t offset = shift;
        WKBPoint decoded{};
        ASSERT_TRUE(wkbReadHeader(bytes, offset, decoded.byteOrder, decoded.wkbType));
        ASSERT_TRUE(wkbReadPoints(bytes, offset, decoded.byteOrder, &decoded.point, 1));
        EXPECT_EQ(offset, bytes.size());
        EXPECT_EQ(decoded.point.x, 1.0);
        EXPECT_EQ(decoded.point.y, 2.0);
    }
}

TEST(WKBStreamTest, ATruncatedStreamIsRefusedAndNothingMoves)
{
    const Bytes whole = fromHex(kPointNDR);
    for (std::size_t length = 0; length < whole.size(); ++length)
    {
        const Bytes bytes(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(length));
        std::size_t offset = 0;
        WKBByteOrder order = WKBByteOrder::wkbXDR;
        WKBGeometryType type = WKBGeometryType::wkbTIN;
        Point point{-1.0, -1.0};

        if (length < WKBHeaderSize)
        {
            EXPECT_FALSE(wkbReadHeader(bytes, offset, order, type)) << length;
            EXPECT_EQ(offset, 0u);
            EXPECT_EQ(order, WKBByteOrder::wkbXDR);
            EXPECT_EQ(type, WKBGeometryType::wkbTIN);
        }
        else
        {
            ASSERT_TRUE(wkbReadHeader(bytes, offset, order, type)) << length;
            EXPECT_FALSE(wkbReadPoints(bytes, offset, order, &point, 1)) << length;
            EXPECT_EQ(offset, WKBHeaderSize);
            EXPECT_EQ(point.x, -1.0);
            EXPECT_EQ(point.y, -1.0);
        }
    }

    // An offset past the end is refused, not wrapped.
    std::size_t offset = whole.size() + 1;
    uint32_t count = 7;
    double value = 7.0;
    EXPECT_FALSE(wkbReadUInt32(whole, offset, WKBByteOrder::wkbNDR, count));
    EXPECT_FALSE(wkbReadDouble(whole, offset, WKBByteOrder::wkbNDR, value));
    EXPECT_EQ(offset, whole.size() + 1);
    EXPECT_EQ(count, 7u);
    EXPECT_EQ(value, 7.0);
}

TEST(WKBStreamTest, AByteThatIsNotAByteOrderIsRefused)
{
    Bytes bytes = fromHex(kPointNDR);
    bytes[0] = 2;
    std::size_t offset = 0;
    WKBByteOrder order = WKBByteOrder::wkbNDR;
    WKBGeometryType type = WKBGeometryType::wkbPoint;
    EXPECT_FALSE(wkbReadHeader(bytes, offset, order, type));
    EXPECT_EQ(offset, 0u);
}

TEST(WKBStreamTest, ACountLargerThanTheStreamIsRefused)
{
    // A line string that claims four thousand million points and holds one.
    Bytes bytes = fromHex("0102000000FFFFFFFF000000000000F03F0000000000000040");
    std::size_t offset = 0;
    WKBLineString line{};
    ASSERT_TRUE(wkbReadHeader(bytes, offset, line.byteOrder, line.wkbType));
    ASSERT_TRUE(wkbReadUInt32(bytes, offset, line.byteOrder, line.numPoints));
    EXPECT_EQ(line.numPoints, std::numeric_limits<uint32_t>::max());

    Point one{-1.0, -1.0};
    const std::size_t before = offset;
    EXPECT_FALSE(wkbReadPoints(bytes, offset, line.byteOrder, &one, line.numPoints));
    EXPECT_EQ(offset, before);
    EXPECT_EQ(one.x, -1.0);

    // No tuples need no storage; some tuples need some.
    EXPECT_TRUE(wkbReadPoints(bytes, offset, line.byteOrder, static_cast<Point *>(nullptr), 0));
    EXPECT_FALSE(wkbReadPoints(bytes, offset, line.byteOrder, static_cast<Point *>(nullptr), 1));
    EXPECT_EQ(offset, before);
}

TEST(WKBStreamTest, AnEWKBCodeIsReadAndReportedInvalid)
{
    // PostGIS: SRID=4326;POINT(1 2). The SRID flag is in the type code.
    const Bytes bytes = fromHex("0101000020E6100000000000000000F03F0000000000000040");
    std::size_t offset = 0;
    WKBByteOrder order{};
    WKBGeometryType type{};
    ASSERT_TRUE(wkbReadHeader(bytes, offset, order, type));
    EXPECT_EQ(static_cast<uint32_t>(type), 0x20000001u);
    EXPECT_FALSE(wkbIsValidType(type));
}

// ============================================================================
// Writing the byte stream
// ============================================================================

TEST(WKBStreamTest, WritesAPointInEitherOrder)
{
    const Point point{1.0, 2.0};
    for (const auto &[order, expected] :
         {std::pair{WKBByteOrder::wkbNDR, kPointNDR}, std::pair{WKBByteOrder::wkbXDR, kPointXDR}})
    {
        Bytes bytes(WKBHeaderSize + sizeof(Point));
        std::size_t offset = 0;
        ASSERT_TRUE(wkbWriteHeader(bytes, offset, order, WKBGeometryType::wkbPoint));
        ASSERT_TRUE(wkbWritePoints(bytes, offset, order, &point, 1));
        EXPECT_EQ(offset, bytes.size());
        EXPECT_EQ(bytes, fromHex(expected));
    }
}

TEST(WKBStreamTest, WritesALineStringZ)
{
    const PointZ points[2] = {{1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}};
    Bytes bytes(WKBHeaderSize + 4 + sizeof(points));
    std::size_t offset = 0;
    ASSERT_TRUE(wkbWriteHeader(bytes, offset, WKBByteOrder::wkbNDR, WKBGeometryType::wkbLineStringZ));
    ASSERT_TRUE(wkbWriteUInt32(bytes, offset, WKBByteOrder::wkbNDR, 2));
    ASSERT_TRUE(wkbWritePoints(bytes, offset, WKBByteOrder::wkbNDR, points, 2));
    EXPECT_EQ(offset, bytes.size());
    EXPECT_EQ(bytes, fromHex(kLineStringZNDR));
}

TEST(WKBStreamTest, WritesAPolygonWithAHole)
{
    const Point exterior[5] = {{0, 0}, {4, 0}, {4, 4}, {0, 4}, {0, 0}};
    const Point hole[4] = {{1, 1}, {2, 1}, {2, 2}, {1, 1}};
    const WKBByteOrder order = WKBByteOrder::wkbXDR;

    Bytes bytes(fromHex(kPolygonXDR).size());
    std::size_t offset = 0;
    ASSERT_TRUE(wkbWriteHeader(bytes, offset, order, WKBGeometryType::wkbPolygon));
    ASSERT_TRUE(wkbWriteUInt32(bytes, offset, order, 2));
    ASSERT_TRUE(wkbWriteUInt32(bytes, offset, order, 5));
    ASSERT_TRUE(wkbWritePoints(bytes, offset, order, exterior, 5));
    ASSERT_TRUE(wkbWriteUInt32(bytes, offset, order, 4));
    ASSERT_TRUE(wkbWritePoints(bytes, offset, order, hole, 4));
    EXPECT_EQ(offset, bytes.size());
    EXPECT_EQ(bytes, fromHex(kPolygonXDR));
}

TEST(WKBStreamTest, WritesACollection)
{
    const WKBByteOrder order = WKBByteOrder::wkbNDR;
    const Point point{1.0, 2.0};
    const Point line[2] = {{0.0, 0.0}, {1.0, 1.0}};

    Bytes bytes(fromHex(kCollectionNDR).size());
    std::size_t offset = 0;
    ASSERT_TRUE(wkbWriteHeader(bytes, offset, order, WKBGeometryType::wkbGeometryCollection));
    ASSERT_TRUE(wkbWriteUInt32(bytes, offset, order, 2));
    ASSERT_TRUE(wkbWriteHeader(bytes, offset, order, WKBGeometryType::wkbPoint));
    ASSERT_TRUE(wkbWritePoints(bytes, offset, order, &point, 1));
    ASSERT_TRUE(wkbWriteHeader(bytes, offset, order, WKBGeometryType::wkbLineString));
    ASSERT_TRUE(wkbWriteUInt32(bytes, offset, order, 2));
    ASSERT_TRUE(wkbWritePoints(bytes, offset, order, line, 2));
    EXPECT_EQ(offset, bytes.size());
    EXPECT_EQ(bytes, fromHex(kCollectionNDR));
}

TEST(WKBStreamTest, WritesPointsWithMeasures)
{
    {
        const PointZM point{1.5, -2.25, 3.0, 4.0};
        Bytes bytes(WKBHeaderSize + sizeof(point));
        std::size_t offset = 0;
        ASSERT_TRUE(wkbWriteHeader(bytes, offset, WKBByteOrder::wkbNDR, WKBGeometryType::wkbPointZM));
        ASSERT_TRUE(wkbWritePoints(bytes, offset, WKBByteOrder::wkbNDR, &point, 1));
        EXPECT_EQ(bytes, fromHex(kPointZMNDR));
    }
    {
        const PointM point{1.0, 2.0, 7.0};
        Bytes bytes(WKBHeaderSize + sizeof(point));
        std::size_t offset = 0;
        ASSERT_TRUE(wkbWriteHeader(bytes, offset, WKBByteOrder::wkbXDR, WKBGeometryType::wkbPointM));
        ASSERT_TRUE(wkbWritePoints(bytes, offset, WKBByteOrder::wkbXDR, &point, 1));
        EXPECT_EQ(bytes, fromHex(kPointMXDR));
    }
}

TEST(WKBStreamTest, ABufferTooSmallIsRefusedAndLeftAlone)
{
    const Point points[2] = {{1.0, 2.0}, {3.0, 4.0}};
    Bytes bytes(31, static_cast<unsigned char>(0x5A)); // one byte short of two points
    const Bytes untouched = bytes;
    std::size_t offset = 0;
    EXPECT_FALSE(wkbWritePoints(bytes, offset, WKBByteOrder::wkbNDR, points, 2));
    EXPECT_EQ(offset, 0u);
    EXPECT_EQ(bytes, untouched);

    offset = 28;
    EXPECT_FALSE(wkbWriteUInt32(bytes, offset, WKBByteOrder::wkbNDR, 1));
    EXPECT_FALSE(wkbWriteDouble(bytes, offset, WKBByteOrder::wkbNDR, 1.0));
    EXPECT_FALSE(wkbWriteHeader(bytes, offset, WKBByteOrder::wkbNDR, WKBGeometryType::wkbPoint));
    EXPECT_EQ(offset, 28u);
    EXPECT_EQ(bytes, untouched);

    offset = bytes.size() + 4;
    EXPECT_FALSE(wkbWriteUInt32(bytes, offset, WKBByteOrder::wkbNDR, 1));
    EXPECT_EQ(bytes, untouched);
}

TEST(WKBStreamTest, EveryDoubleSurvivesEitherOrderBitForBit)
{
    const double values[] = {0.0, -0.0, 1.0, -1.0, 1e-310 /* subnormal */, 4.9e-324,
                             std::numeric_limits<double>::max(), std::numeric_limits<double>::lowest(),
                             std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(),
                             std::numeric_limits<double>::quiet_NaN(), 3.141592653589793};
    for (const WKBByteOrder order : {WKBByteOrder::wkbNDR, WKBByteOrder::wkbXDR})
    {
        for (const double value : values)
        {
            std::array<unsigned char, 8> bytes{};
            std::size_t offset = 0;
            ASSERT_TRUE(wkbWriteDouble(bytes, offset, order, value));
            double back = 0.0;
            offset = 0;
            ASSERT_TRUE(wkbReadDouble(bytes, offset, order, back));
            EXPECT_EQ(std::memcmp(&back, &value, sizeof(double)), 0);
        }
    }
}

TEST(WKBStreamTest, TheTwoOrdersAreMirrorImages)
{
    std::array<unsigned char, 8> little{}, big{};
    std::size_t offset = 0;
    ASSERT_TRUE(wkbWriteDouble(little, offset, WKBByteOrder::wkbNDR, -123.456));
    offset = 0;
    ASSERT_TRUE(wkbWriteDouble(big, offset, WKBByteOrder::wkbXDR, -123.456));
    for (std::size_t i = 0; i < 8; ++i)
        EXPECT_EQ(little[i], big[7 - i]);

    std::array<unsigned char, 4> word{};
    offset = 0;
    ASSERT_TRUE(wkbWriteUInt32(word, offset, WKBByteOrder::wkbXDR, 0x01020304u));
    EXPECT_EQ(word, (std::array<unsigned char, 4>{1, 2, 3, 4}));
    offset = 0;
    ASSERT_TRUE(wkbWriteUInt32(word, offset, WKBByteOrder::wkbNDR, 0x01020304u));
    EXPECT_EQ(word, (std::array<unsigned char, 4>{4, 3, 2, 1}));
}

TEST(WKBStreamTest, TheNativeOrderIsTheOneMemoryUses)
{
    const uint32_t value = 0x01020304u;
    unsigned char memory[4];
    std::memcpy(memory, &value, 4);
    std::array<unsigned char, 4> written{};
    std::size_t offset = 0;
    ASSERT_TRUE(wkbWriteUInt32(written, offset, wkbNativeByteOrder(), value));
    EXPECT_EQ(std::memcmp(memory, written.data(), 4), 0);
}
