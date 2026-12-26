# distutils: language = c++
# cython: language_level = 3
"""
Cython declarations for the C++ v2.0.0 interfaces in ``hydrocouplespatial.h``.
"""

from libcpp cimport bool as bint
from libcpp.vector cimport vector
from libcpp.string cimport string
from libcpp.memory cimport unique_ptr
from libc.stdint cimport int64_t, uint8_t, uint64_t

cimport _hydrocouple._core as cpp


cdef extern from "<span>" namespace "std":
    cdef cppclass span_const_double "std::span<const double>":
        span_const_double()
        span_const_double(const double* data, size_t size)
        const double* data() const
        size_t size() const
    cdef cppclass span_double "std::span<double>":
        span_double()
        span_double(double* data, size_t size)
        double* data() const
        size_t size() const
    cdef cppclass span_const_int64 "std::span<const int64_t>":
        span_const_int64()
        const int64_t* data() const
        size_t size() const
    cdef cppclass span_const_uint8 "std::span<const uint8_t>":
        span_const_uint8()
        const uint8_t* data() const
        size_t size() const


cdef extern from "hydrocouplespatial.h" namespace "HydroCouple::Spatial":

    # ------------------------------------------------------------------
    # Enums
    # ------------------------------------------------------------------
    cdef enum class MeshLocation(uint8_t):
        Node
        Edge
        Face
        Volume

    cdef enum class VectorBasis(uint8_t):
        Unknown
        Cartesian
        EastNorthUp
        NormalTangential
        AlongEntity

    cdef enum class VerticalCoordinateKind(uint8_t):
        Unknown
        Sigma
        ZLevel
        ZStar
        Hybrid
        Isopycnal
        DepthBelowSurface

    cdef enum class CrossSectionKind(uint8_t):
        Unknown
        StationElevation
        WidthElevation
        Analytic

    cdef enum class SpatialDataType:
        Scalar
        MultiScalar
        Vector
        Tensor

    cdef enum class RegularGridType:
        Cartesian
        Rectilinear
        Curvilinear

    cdef enum class IGeometry_GeometryType "HydroCouple::Spatial::IGeometry::GeometryType":
        Geometry
        Point
        LineString
        Polygon
        Triangle

    cdef enum class IRaster_RasterDataType "HydroCouple::Spatial::IRaster::RasterDataType":
        Unknown
        Byte
        UInt16
        Int16
        UInt32
        Int32
        Float32
        Float64

    # ------------------------------------------------------------------
    # Forward declarations
    # ------------------------------------------------------------------
    cdef cppclass IEdge
    cdef cppclass IMeshView
    cdef cppclass IPoint
    cdef cppclass IPolygon
    cdef cppclass IPolyhedralSurface
    cdef cppclass IMultiCurve
    cdef cppclass IMultiPolygon
    cdef cppclass IRasterBand

    # ------------------------------------------------------------------
    # SRS / envelope
    # ------------------------------------------------------------------
    cdef cppclass ISpatialReferenceSystem:
        int authSRID() except + nogil const
        const string& authName() except + nogil const
        const string& srText() except + nogil const
        cpp.IUnit_DistanceUnits distanceUnits() except + nogil const
        const string& verticalAuthName() except + nogil const
        int verticalAuthSRID() except + nogil const
        const string& verticalSrText() except + nogil const
        cpp.IUnit_DistanceUnits verticalDistanceUnits() except + nogil const

    cdef cppclass IEnvelope:
        double minX() except + nogil const
        double maxX() except + nogil const
        double minY() except + nogil const
        double maxY() except + nogil const
        double minZ() except + nogil const
        double maxZ() except + nogil const

    # ------------------------------------------------------------------
    # Geometry hierarchy
    # ------------------------------------------------------------------
    cdef cppclass IGeometry:
        const string& id() except + nogil const
        int64_t index() except + nogil const
        int dimension() except + nogil const
        int coordinateDimension() except + nogil const
        IGeometry_GeometryType geometryType() except + nogil const
        ISpatialReferenceSystem* spatialReferenceSystem() except + nogil const
        IEnvelope* envelope() except + nogil const
        string getWKT() except + nogil const
        vector[unsigned char] getWKB() except + nogil const
        bint isEmpty() except + nogil const
        bint isSimple() except + nogil const
        bint is3D() except + nogil const
        bint isMeasured() except + nogil const
        unique_ptr[IGeometry] boundary() except + nogil const
        bint equals(const IGeometry& geom) except + nogil const
        bint disjoint(const IGeometry& geom) except + nogil const
        bint intersects(const IGeometry& geom) except + nogil const
        bint touches(const IGeometry& geom) except + nogil const
        bint crosses(const IGeometry& geom) except + nogil const
        bint within(const IGeometry& geom) except + nogil const
        bint contains(const IGeometry& geom) except + nogil const
        bint overlaps(const IGeometry& geom) except + nogil const
        bint relate(const IGeometry& geom,
                    const string& intersectionPatternMatrix) except + nogil const
        unique_ptr[IGeometry] locateAlong(double value) except + nogil const
        unique_ptr[IGeometry] locateBetween(double mStart,
                                            double mEnd) except + nogil const
        double distance(const IGeometry& geom) except + nogil const
        unique_ptr[IGeometry] buffer(double bufferDistance) except + nogil const
        unique_ptr[IGeometry] convexHull() except + nogil const
        unique_ptr[IGeometry] intersection(const IGeometry& geom) except + nogil const
        unique_ptr[IGeometry] unionG(const IGeometry& geom) except + nogil const
        unique_ptr[IGeometry] difference(const IGeometry& geom) except + nogil const
        unique_ptr[IGeometry] symmetricDifference(
            const IGeometry& geom) except + nogil const

    cdef cppclass IGeometryCollection(IGeometry):
        int64_t geometryCount() except + nogil const
        IGeometry* geometry(int64_t index) except + nogil const

    cdef cppclass IPoint(IGeometry):
        double x() except + nogil const
        double y() except + nogil const
        double z() except + nogil const
        double m() except + nogil const

    cdef cppclass IMultiPoint(IGeometryCollection):
        IPoint* point(int64_t index) except + nogil const

    cdef cppclass IVertex(IPoint):
        IEdge* edge() except + nogil const

    cdef cppclass ICurve(IGeometry):
        double length() except + nogil const
        IPoint* startPoint() except + nogil const
        IPoint* endPoint() except + nogil const
        bint isClosed() except + nogil const
        bint isRing() except + nogil const

    cdef cppclass IMultiCurve(IGeometryCollection):
        bint isClosed() except + nogil const
        double length() except + nogil const

    cdef cppclass ILineString(ICurve):
        int64_t pointCount() except + nogil const
        IPoint* point(int64_t index) except + nogil const

    cdef cppclass IMultiLineString(IMultiCurve):
        ILineString* lineString(int64_t index) except + nogil const

    cdef cppclass ISurface(IGeometry):
        double area() except + nogil const
        unique_ptr[IPoint] centroid() except + nogil const
        unique_ptr[IPoint] pointOnSurface() except + nogil const
        unique_ptr[IMultiCurve] boundaryMultiCurve() except + nogil const

    cdef cppclass IMultiSurface(IGeometryCollection):
        double area() except + nogil const
        unique_ptr[IPoint] centroid() except + nogil const
        unique_ptr[IPoint] pointOnSurface() except + nogil const

    cdef cppclass IPolygon(ISurface):
        ILineString* exteriorRing() except + nogil const
        int64_t interiorRingCount() except + nogil const
        ILineString* interiorRing(int64_t index) except + nogil const
        IEdge* edge() except + nogil const
        IPolyhedralSurface* polyhedralSurface() except + nogil const

    cdef cppclass IMultiPolygon(IMultiSurface):
        IPolygon* polygon(int64_t index) except + nogil const

    cdef cppclass ITriangle(IPolygon):
        IVertex* vertex1() except + nogil const
        IVertex* vertex2() except + nogil const
        IVertex* vertex3() except + nogil const
        IVertex* vertex(int64_t index) except + nogil const

    cdef cppclass IEdge:
        int64_t index() except + nogil const
        IVertex* orig() except + nogil const
        IVertex* dest() except + nogil const
        IPolygon* left() except + nogil const
        IPolygon* right() except + nogil const
        IPolygon* face() except + nogil const
        IEdge* rot() except + nogil const
        IEdge* invRot() except + nogil const
        IEdge* sym() except + nogil const
        IEdge* origNext() except + nogil const
        IEdge* origPrev() except + nogil const
        IEdge* destNext() except + nogil const
        IEdge* destPrev() except + nogil const
        IEdge* leftNext() except + nogil const
        IEdge* leftPrev() except + nogil const
        IEdge* rightNext() except + nogil const
        IEdge* rightPrev() except + nogil const

    # ------------------------------------------------------------------
    # Bulk mesh view
    # ------------------------------------------------------------------
    cdef cppclass IMeshView:
        int64_t nodeCount() except + nogil const
        int64_t edgeCount() except + nogil const
        int64_t faceCount() except + nogil const
        span_const_double nodeX() except + nogil const
        span_const_double nodeY() except + nogil const
        span_const_double nodeZ() except + nogil const
        span_const_int64 faceNodeOffsets() except + nogil const
        span_const_int64 faceNodes() except + nogil const
        span_const_int64 edgeNodes() except + nogil const
        span_const_int64 faceEdgeOffsets() except + nogil const
        span_const_int64 faceEdges() except + nogil const
        span_const_int64 edgeFaces() except + nogil const
        span_const_double faceX() except + nogil const
        span_const_double faceY() except + nogil const
        span_const_double faceAreas() except + nogil const
        span_const_double edgeLengths() except + nogil const
        span_const_double edgeNormalX() except + nogil const
        span_const_double edgeNormalY() except + nogil const

    # ------------------------------------------------------------------
    # Network / polyhedral surface / TIN
    # ------------------------------------------------------------------
    cdef cppclass INetwork(cpp.IIdentity):
        int64_t edgeCount() except + nogil const
        IEdge* edge(int64_t index) except + nogil const
        int64_t vertexCount() except + nogil const
        IVertex* vertex(int64_t index) except + nogil const
        const IMeshView* meshView() except + nogil const

    cdef cppclass IPolyhedralSurface(ISurface):
        int64_t patchCount() except + nogil const
        IPolygon* patch(int64_t index) except + nogil const
        int64_t vertexCount() except + nogil const
        IVertex* vertex(int64_t index) except + nogil const
        unique_ptr[IMultiPolygon] boundingPolygons(
            const IPolygon* polygon) except + nogil const
        bint isClosed() except + nogil const
        const IMeshView* meshView() except + nogil const

    cdef cppclass ITIN(IPolyhedralSurface):
        ITriangle* triangle(int64_t index) except + nogil const

    # ------------------------------------------------------------------
    # Raster
    # ------------------------------------------------------------------
    cdef cppclass IRaster(cpp.IIdentity):
        int64_t xSize() except + nogil const
        int64_t ySize() except + nogil const
        int64_t rasterBandCount() except + nogil const
        void addRasterBand(IRaster_RasterDataType dataType) except +
        ISpatialReferenceSystem* spatialReferenceSystem() except + nogil const
        void geoTransformation(double* transformationMatrix) except + nogil const
        IRasterBand* getRasterBand(int64_t bandIndex) except + nogil const

    cdef cppclass IRasterBand(cpp.IIdentity):
        int64_t xSize() except + nogil const
        int64_t ySize() except + nogil const
        IRaster* raster() except + nogil const
        IRaster_RasterDataType dataType() except + nogil const
        bint read(int64_t xOffset, int64_t yOffset, int64_t xSize,
                  int64_t ySize, const cpp.BufferDescriptor& destination,
                  string* message) except + nogil const
        bint write(int64_t xOffset, int64_t yOffset, int64_t xSize,
                   int64_t ySize, const cpp.BufferDescriptor& source,
                   string* message) except + nogil
        double noData() except + nogil const

    # ------------------------------------------------------------------
    # Regular grids
    # ------------------------------------------------------------------
    cdef cppclass IRegularGrid2D(cpp.IIdentity):
        ISpatialReferenceSystem* spatialReferenceSystem() except + nogil const
        RegularGridType gridType() except + nogil const
        int64_t numXNodes() except + nogil const
        int64_t numYNodes() except + nogil const
        double xNodeLocation(int64_t xNodeIndex, int64_t yNodeIndex) except + nogil const
        double yNodeLocation(int64_t xNodeIndex, int64_t yNodeIndex) except + nogil const
        span_const_double nodeXs() except + nogil const
        span_const_double nodeYs() except + nogil const
        bint isActive(int64_t xCellIndex, int64_t yCellIndex) except + nogil const
        span_const_uint8 activeCells() except + nogil const

    cdef cppclass IRegularGrid3D(cpp.IIdentity):
        ISpatialReferenceSystem* spatialReferenceSystem() except + nogil const
        RegularGridType gridType() except + nogil const
        int64_t numXNodes() except + nogil const
        int64_t numYNodes() except + nogil const
        int64_t numZNodes() except + nogil const
        double xNodeLocation(int64_t xNodeIndex, int64_t yNodeIndex) except + nogil const
        double yNodeLocation(int64_t xNodeIndex, int64_t yNodeIndex) except + nogil const
        double zNodeLocation(int64_t xNodeIndex, int64_t yNodeIndex, int64_t zNodeIndex) except + nogil const
        span_const_double nodeXs() except + nogil const
        span_const_double nodeYs() except + nogil const
        span_const_double nodeZs() except + nogil const
        bint isActive(int64_t xCellIndex, int64_t yCellIndex, int64_t zCellIndex) except + nogil const
        span_const_uint8 activeCells() except + nogil const

    # ------------------------------------------------------------------
    # Spatial component data items (metadata; data plane inherited)
    # ------------------------------------------------------------------
    cdef cppclass IGeometryComponentDataItem(cpp.IComponentDataItem):
        IGeometry_GeometryType geometryType() except + nogil const
        int64_t geometryCount() except + nogil const
        IGeometry* geometry(int64_t geometryIndex) except + nogil const
        cpp.IDimension* geometryDimension() except + nogil const
        IEnvelope* envelope() except + nogil const

    cdef cppclass INetworkComponentDataItem(cpp.IComponentDataItem):
        INetwork* network() except + nogil const
        MeshLocation location() except + nogil const
        SpatialDataType networkDataType() except + nogil const
        VectorBasis vectorBasis() except + nogil const
        cpp.IDimension* entityDimension() except + nogil const

    cdef cppclass IPolyhedralSurfaceComponentDataItem(cpp.IComponentDataItem):
        MeshLocation location() except + nogil const
        SpatialDataType meshDataType() except + nogil const
        VectorBasis vectorBasis() except + nogil const
        IPolyhedralSurface* polyhedralSurface() except + nogil const
        cpp.IDimension* entityDimension() except + nogil const

    cdef cppclass ITINComponentDataItem(IPolyhedralSurfaceComponentDataItem):
        ITIN* TIN() except + nogil const

    cdef cppclass IRasterComponentDataItem(cpp.IComponentDataItem):
        IRaster* raster() except + nogil const
        cpp.IDimension* xDimension() except + nogil const
        cpp.IDimension* yDimension() except + nogil const
        cpp.IDimension* bandDimension() except + nogil const

    cdef cppclass IRegularGrid2DComponentDataItem(cpp.IComponentDataItem):
        IRegularGrid2D* grid() except + nogil const
        MeshLocation location() except + nogil const
        cpp.IDimension* xCellDimension() except + nogil const
        cpp.IDimension* yCellDimension() except + nogil const
        cpp.IDimension* cellEdgeDimension() except + nogil const
        cpp.IDimension* cellVertexDimension() except + nogil const

    cdef cppclass IRegularGrid3DComponentDataItem(cpp.IComponentDataItem):
        IRegularGrid3D* grid() except + nogil const
        MeshLocation location() except + nogil const
        cpp.IDimension* xCellDimension() except + nogil const
        cpp.IDimension* yCellDimension() except + nogil const
        cpp.IDimension* zCellDimension() except + nogil const
        cpp.IDimension* cellFaceDimension() except + nogil const
        cpp.IDimension* cellVertexDimension() except + nogil const

    # ------------------------------------------------------------------
    # Vertical structure: coordinates, layering, cross-sections
    # ------------------------------------------------------------------
    cdef cppclass IVerticalCoordinate:
        VerticalCoordinateKind kind() except + nogil const
        int64_t layerCount() except + nogil const
        int64_t columnCount() except + nogil const
        bint isTimeVarying() except + nogil const
        uint64_t geometryEpoch() except + nogil const
        double interfaceElevation(int64_t cellIndex,
                                  int64_t interfaceIndex) except + nogil const
        span_const_double interfaceElevations() except + nogil const

    cdef cppclass ILayering:
        cpp.IDimension* layerDimension() except + nogil const
        IVerticalCoordinate* verticalCoordinate() except + nogil const

    cdef cppclass ILayeredMeshComponentDataItem(
            IPolyhedralSurfaceComponentDataItem, ILayering):
        pass

    cdef cppclass ICrossSection:
        CrossSectionKind kind() except + nogil const
        double invertElevation() except + nogil const
        double topWidth(double stage) except + nogil const
        double storageArea(double stage) except + nogil const
        double flowArea(double stage) except + nogil const
        double wettedPerimeter(double stage) except + nogil const
        void evaluate(span_const_double stages, span_double topWidths,
                      span_double storageAreas, span_double flowAreas,
                      span_double wettedPerimeters) except + nogil const
        int64_t stationCount() except + nogil const
        void stations(double* stations, double* elevations) except + nogil const

    cdef cppclass ILayeredNetworkComponentDataItem(
            INetworkComponentDataItem, ILayering):
        ICrossSection* crossSection(int64_t entityIndex) except + nogil const


cdef extern from "layered_casts.h" namespace "HydroCouple::Python":
    ILayering* asLayering(cpp.IComponentDataItem* item)
    ILayeredMeshComponentDataItem* asLayeredMesh(cpp.IComponentDataItem* item)
    ILayeredNetworkComponentDataItem* asLayeredNetwork(
        cpp.IComponentDataItem* item)


cdef extern from "interface_casts.h" namespace "HydroCouple::Python":
    IPoint* asPoint(IGeometry* g)
    IVertex* asVertex(IGeometry* g)
    ILineString* asLineString(IGeometry* g)
    ISurface* asSurface(IGeometry* g)
    IPolygon* asPolygon(IGeometry* g)
    ITriangle* asTriangle(IGeometry* g)
    IPolyhedralSurface* asPolyhedralSurface(IGeometry* g)
    ITIN* asTIN(IGeometry* g)
    IGeometryCollection* asGeometryCollection(IGeometry* g)
    IMultiPoint* asMultiPoint(IGeometry* g)
    IMultiCurve* asMultiCurve(IGeometry* g)
    IMultiLineString* asMultiLineString(IGeometry* g)
    IMultiSurface* asMultiSurface(IGeometry* g)
    IMultiPolygon* asMultiPolygon(IGeometry* g)
    IGeometryComponentDataItem* asGeometryItem(cpp.IComponentDataItem* item)
    INetworkComponentDataItem* asNetworkItem(cpp.IComponentDataItem* item)
    IPolyhedralSurfaceComponentDataItem* asPolyhedralSurfaceItem(
        cpp.IComponentDataItem* item)
    ITINComponentDataItem* asTINItem(cpp.IComponentDataItem* item)
    IRasterComponentDataItem* asRasterItem(cpp.IComponentDataItem* item)
    IRegularGrid2DComponentDataItem* asRegularGrid2DItem(
        cpp.IComponentDataItem* item)
    IRegularGrid3DComponentDataItem* asRegularGrid3DItem(
        cpp.IComponentDataItem* item)
