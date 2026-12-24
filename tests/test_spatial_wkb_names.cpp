/*!
 * \file test_spatial_wkb_names.cpp
 * \brief The WKB header beside global names spelled like its own.
 *
 * The header used to declare Point, PointZ, LinearRing and the rest in the global
 * namespace. macOS declares a global ::Point (MacTypes.h, reached through
 * CoreFoundation and most Apple frameworks), so including both failed to compile.
 * This file is that case: it compiles only while everything the header declares is
 * inside HydroCouple::Spatial::WKB.
 */

#if defined(__APPLE__)
#  include <MacTypes.h> // ::Point { short v; short h; }
#else
struct Point
{
    short v;
    short h;
};
#endif

// Global names of the header's other spellings, as an application might have them.
struct PointZ { float value; };
struct LinearRing { int unused; };
struct WKBPoint { int unused; };
struct CoordinateBuffer2D { int unused; };
enum WKBByteOrder { wkbXDR = 7, wkbNDR = 8 };
enum WKBGeometryType { wkbPoint = 100 };
union WKBGeometry { int unused; };

#include "hydrocouplespatialwkb.h"

#include <gtest/gtest.h>

#include <type_traits>

TEST(WKBNamesTest, TheHeaderDeclaresNothingInTheGlobalNamespace)
{
    namespace wkb = HydroCouple::Spatial::WKB;

    EXPECT_FALSE((std::is_same_v<::Point, wkb::Point>));
    EXPECT_EQ(sizeof(::Point), 2 * sizeof(short));
    EXPECT_EQ(sizeof(wkb::Point), 2 * sizeof(double));
    EXPECT_FALSE((std::is_same_v<::WKBPoint, wkb::WKBPoint>));
    EXPECT_FALSE((std::is_same_v<::WKBGeometry, wkb::WKBGeometry>));

    // The global enumerators keep their own values.
    EXPECT_EQ(static_cast<int>(::wkbNDR), 8);
    EXPECT_EQ(static_cast<int>(wkb::WKBByteOrder::wkbNDR), 1);
    EXPECT_EQ(static_cast<int>(::wkbPoint), 100);
    EXPECT_EQ(static_cast<int>(wkb::WKBGeometryType::wkbPoint), 1);
}
