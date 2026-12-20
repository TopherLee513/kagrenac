/**
 * @file sunder/include/sunder/nif_structs.hpp
 * @brief Structured fields and block data used to represent NIF files.
 */

// Auto-generated from nif.xml (NifTools) — TES3 / NetImmerse 4.0.0.2 focused
// Source: nif.xml version 0.10.0.0
// Regenerate: python3 scripts/gen_nif_structs.py
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>

namespace sunder::nif {

// ===========================================================================
// Basics
// ===========================================================================
using nif_byte   = uint8_t;
using nif_sbyte  = int8_t;
using nif_ushort = uint16_t;
using nif_short  = int16_t;
using nif_uint   = uint32_t;
using nif_int    = int32_t;
using ulittle32  = uint32_t;
using hfloat     = uint16_t;
using normbyte   = uint8_t;  // (b/255)*2-1
using FileVersion = uint32_t;
using BlockTypeIndex = uint16_t;
using StringOffset = uint32_t;
using NiFixedString = uint32_t;
using Ptr = int32_t;  // block index; -1 = null
using Ref = int32_t;  // block index; -1 = null

// NIF bool: 32-bit through 4.0.0.2 inclusive; 8-bit from 4.1.0.1
using NifBool32 = uint32_t;
using NifBool8  = uint8_t;

constexpr FileVersion VER_4_0_0_2  = 0x04000002;  // Morrowind
constexpr FileVersion VER_4_2_2_0  = 0x04020200;
constexpr FileVersion VER_10_0_1_0 = 0x0A000100;
constexpr FileVersion VER_20_0_0_4 = 0x14000004;
constexpr FileVersion VER_20_2_0_7 = 0x14020007;

// ===========================================================================
// Enums / bitflags (subset used by TES3 mesh path)
// ===========================================================================
enum class ApplyMode : uint32_t {
    APPLY_REPLACE = 0,
    APPLY_DECAL = 1,
    APPLY_MODULATE = 2,
    APPLY_HILIGHT = 3,
    APPLY_HILIGHT2 = 4,
};

enum class TexType : uint32_t {
    BASE_MAP = 0,
    DARK_MAP = 1,
    DETAIL_MAP = 2,
    GLOSS_MAP = 3,
    GLOW_MAP = 4,
    BUMP_MAP = 5,
    NORMAL_MAP = 6,
    PARALLAX_MAP = 7,
    DECAL_0_MAP = 8,
    DECAL_1_MAP = 9,
    DECAL_2_MAP = 10,
    DECAL_3_MAP = 11,
};

enum class KeyType : uint32_t {
    LINEAR_KEY = 1,
    QUADRATIC_KEY = 2,
    TBC_KEY = 3,
    XYZ_ROTATION_KEY = 4,
    CONST_KEY = 5,
};

enum class PixelLayout : uint32_t {
    LAY_PALETTIZED_8 = 0,
    LAY_HIGH_COLOR_16 = 1,
    LAY_TRUE_COLOR_32 = 2,
    LAY_COMPRESSED = 3,
    LAY_BUMPMAP = 4,
    LAY_PALETTIZED_4 = 5,
    LAY_DEFAULT = 6,
    LAY_SINGLE_COLOR_8 = 7,
    LAY_SINGLE_COLOR_16 = 8,
    LAY_SINGLE_COLOR_32 = 9,
    LAY_DOUBLE_COLOR_32 = 10,
    LAY_DOUBLE_COLOR_64 = 11,
    LAY_FLOAT_COLOR_32 = 12,
    LAY_FLOAT_COLOR_64 = 13,
    LAY_FLOAT_COLOR_128 = 14,
    LAY_SINGLE_COLOR_4 = 15,
    LAY_DEPTH_24_X8 = 16,
};

enum class MipMapFormat : uint32_t {
    MIP_FMT_NO = 0,
    MIP_FMT_YES = 1,
    MIP_FMT_DEFAULT = 2,
};

enum class AlphaFormat : uint32_t {
    ALPHA_NONE = 0,
    ALPHA_BINARY = 1,
    ALPHA_SMOOTH = 2,
    ALPHA_DEFAULT = 3,
};

enum class TexClampMode : uint32_t {
    CLAMP_S_CLAMP_T = 0,
    CLAMP_S_WRAP_T = 1,
    WRAP_S_CLAMP_T = 2,
    WRAP_S_WRAP_T = 3,
};

enum class TexFilterMode : uint32_t {
    FILTER_NEAREST = 0,
    FILTER_BILERP = 1,
    FILTER_TRILERP = 2,
    FILTER_NEAREST_MIPNEAREST = 3,
    FILTER_NEAREST_MIPLERP = 4,
    FILTER_BILERP_MIPNEAREST = 5,
    FILTER_ANISOTROPIC = 6,
};

enum class CycleType : uint32_t {
    CYCLE_LOOP = 0,
    CYCLE_REVERSE = 1,
    CYCLE_CLAMP = 2,
};

enum class BillboardMode : uint16_t {
    ALWAYS_FACE_CAMERA = 0,
    ROTATE_ABOUT_UP = 1,
    RIGID_FACE_CAMERA = 2,
    ALWAYS_FACE_CENTER = 3,
    RIGID_FACE_CENTER = 4,
    BSROTATE_ABOUT_UP = 5,
    ROTATE_ABOUT_UP2 = 9,
    UNKNOWN_8 = 8,
    UNKNOWN_10 = 10,
    UNKNOWN_11 = 11,
    UNKNOWN_12 = 12,
};

enum class StencilTestFunc : uint32_t {
    TEST_NEVER = 0,
    TEST_LESS = 1,
    TEST_EQUAL = 2,
    TEST_LESS_EQUAL = 3,
    TEST_GREATER = 4,
    TEST_NOT_EQUAL = 5,
    TEST_GREATER_EQUAL = 6,
    TEST_ALWAYS = 7,
};

enum class StencilAction : uint32_t {
    ACTION_KEEP = 0,
    ACTION_ZERO = 1,
    ACTION_REPLACE = 2,
    ACTION_INCREMENT = 3,
    ACTION_DECREMENT = 4,
    ACTION_INVERT = 5,
};

enum class CoordGenType : uint32_t {
    CG_WORLD_PARALLEL = 0,
    CG_WORLD_PERSPECTIVE = 1,
    CG_SPHERE_MAP = 2,
    CG_SPECULAR_CUBE_MAP = 3,
    CG_DIFFUSE_CUBE_MAP = 4,
};

enum class TransformMethod : uint32_t {
    Maya_Deprecated = 0,
    Max = 1,
    Maya = 2,
};

enum class EndianType : uint8_t {
    ENDIAN_BIG = 0,
    ENDIAN_LITTLE = 1,
};

enum class BoundVolumeType : uint32_t {
    BASE_BV = 0xffffffff,
    SPHERE_BV = 0,
    BOX_BV = 1,
    CAPSULE_BV = 2,
    UNION_BV = 4,
    HALFSPACE_BV = 5,
};

// ===========================================================================
// Math structs
// ===========================================================================
struct Vector2 {
    float x{}, y{};
};

struct Vector3 {
    float x{};
    float y{};
    float z{};
};

struct Vector4 {
    float x{};
    float y{};
    float z{};
    float w{};
};

struct Color3 {
    float r{};
    float g{};
    float b{};
};

struct Color4 {
    float r{};
    float g{};
    float b{};
    float a{};
};

struct Quaternion {
    float w = 1.0;
    float x = 0.0;
    float y = 0.0;
    float z = 0.0;
};

struct TexCoord {
    float u{};
    float v{};
};

struct Triangle {
    uint16_t v1{};
    uint16_t v2{};
    uint16_t v3{};
};

struct Matrix22 {
    float m11 = 1.0;
    float m21 = 0.0;
    float m12 = 0.0;
    float m22 = 1.0;
};

struct Matrix33 {
    float m11 = 1.0;
    float m21 = 0.0;
    float m31 = 0.0;
    float m12 = 0.0;
    float m22 = 1.0;
    float m32 = 0.0;
    float m13 = 0.0;
    float m23 = 0.0;
    float m33 = 1.0;
};

struct Matrix44 {
    float m11 = 1.0;
    float m21 = 0.0;
    float m31 = 0.0;
    float m41 = 0.0;
    float m12 = 0.0;
    float m22 = 1.0;
    float m32 = 0.0;
    float m42 = 0.0;
    float m13 = 0.0;
    float m23 = 0.0;
    float m33 = 1.0;
    float m43 = 0.0;
    float m14 = 0.0;
    float m24 = 0.0;
    float m34 = 0.0;
    float m44 = 1.0;
};

struct NiBound {
    Vector3 Center{};
    float Radius{};
};

struct NiTransform {
    Matrix33 Rotation{};
    Vector3 Translation{};
    float Scale = 1.0;
};

struct TBC {
    float t{};
    float b{};
    float c{};
};

// ===========================================================================
// Shared helper structs
// ===========================================================================
struct SizedString {
    uint32_t Length{};
    std::vector<char> Value; // len=Length
};

struct ByteArray {
    uint32_t Data_Size{};
    std::vector<uint8_t> Data; // len=Data Size
};

struct MipMap {
    uint32_t Width{};
    uint32_t Height{};
    uint32_t Offset{};
};

struct TexDesc {
    int32_t Source{}; // ->NiSourceTexture, since 3.3.0.13
    TexClampMode Clamp_Mode{}; // until 20.0.0.5
    TexFilterMode Filter_Mode{}; // until 20.0.0.5
    uint32_t UV_Set = 0; // until 20.0.0.5
    int16_t PS2_L{}; // until 10.4.0.1
    int16_t PS2_K{}; // until 10.4.0.1
    uint16_t Unknown_Short_1{}; // until 4.1.0.12
};

struct MatchGroup {
    uint16_t Num_Vertices{};
    std::vector<uint16_t> Vertex_Indices; // len=Num Vertices
};

struct FormatPrefs {
    PixelLayout Pixel_Layout{};
    MipMapFormat Use_Mipmaps{};
    AlphaFormat Alpha_Format{};
};

struct BoneVertData {
    uint16_t Index{};
    float Weight{};
};

struct BoxBV {
    Vector3 Center{};
    std::array<Vector3, 3> Axis{};
    Vector3 Extent{};
};

struct CapsuleBV {
    Vector3 Center{};
    Vector3 Origin{};
    float Extent{};
    float Radius{};
};

// Secondary types needed by BV / controllers (expand from nif.xml as needed)
struct NiPlane { Vector3 normal{}; float constant{}; };
struct UnionBV { uint32_t Num_BV{}; /* nested BoundingVolume list: parse ad hoc */ };
struct Key { float time{}; /* value + interpolant depend on template type */ };
struct KeyGroup { uint32_t num_keys{}; uint32_t interpolation{}; /* keys follow */ };
struct QuatKey { float time{}; Quaternion value{}; };
struct BoneData { /* NiSkinData bone entry — see nif.xml SkinData/BoneData */ };
struct SkinPartition { /* NiSkinPartition partition blob */ };
struct Morph { /* NiMorphData morph target */ };
struct ByteColor4 { uint8_t r{}, g{}, b{}, a{}; };
enum class SourceVertexMode : uint32_t { S_VERT_MODE_IGNORE = 0, S_VERT_MODE_EMISSIVE = 1, S_VERT_MODE_AMB_DIFF = 2 };
enum class LightingMode : uint32_t { LIGHTING_E_A_D = 0, LIGHTING_E_A_D_SPEC = 1 };
enum class StencilDrawMode : uint32_t { DRAW_CCW_OR_BOTH = 0, DRAW_CCW = 1, DRAW_CW = 2, DRAW_BOTH = 3 };

struct HalfSpaceBV {
    NiPlane Plane{};
    Vector3 Center{};
};

struct BoundingVolume {
    BoundVolumeType Collision_Type{};
    NiBound Sphere{};      // if Collision_Type == 0
    BoxBV Box{};           // if Collision_Type == 1
    CapsuleBV Capsule{};   // if Collision_Type == 2
    UnionBV Union_BV{};    // if Collision_Type == 4
    HalfSpaceBV Half_Space{}; // if Collision_Type == 5
};

// Bitfield flag bags (stored as ushort in file; decode bits as needed)
using AlphaFlags          = uint16_t;
using VertexColorFlags    = uint16_t;
using ZBufferFlags        = uint16_t;
using TimeControllerFlags = uint16_t;
using NiGeometryDataFlags = uint16_t;  // low 6 bits = num UV sets on TES3
enum class SpecularFlags : uint16_t { SPECULAR_DISABLED = 0, SPECULAR_ENABLED = 1 };
enum class WireframeFlags : uint16_t { WIREFRAME_DISABLED = 0, WIREFRAME_ENABLED = 1 };

// ===========================================================================
// Header / Footer (TES3)
// ===========================================================================
struct NifHeader_TES3 {
    // HeaderString: newline-terminated ("NetImmerse File Format, Version 4.0.0.2\n")
    std::string header_string;
    FileVersion version = VER_4_0_0_2;
    uint32_t num_blocks = 0;
    // Pre-5.0.0.1: each block begins with SizedString type name
};

struct NifFooter_TES3 {
    uint32_t num_roots = 0;
    std::vector<Ref> roots;
};

// ===========================================================================
// NiObject hierarchy — TES3 fields only (compose parents in reader order)
// ===========================================================================
// NiObject
struct NiObject {
    // no additional fields beyond parent
};

// NiObjectNET : NiObject
struct NiObjectNET {
    // binary layout = NiObject fields, then:
    std::string Name{};
    int32_t Extra_Data{}; // ->NiExtraData, since 3.0, until 4.2.2.0
    int32_t Controller{}; // ->NiTimeController, since 3.0
};

// NiAVObject : NiObjectNET
struct NiAVObject {
    // binary layout = NiObjectNET fields, then:
    uint16_t Flags{}; // since 3.0
    Vector3 Translation{};
    Matrix33 Rotation{};
    float Scale = 1.0;
    Vector3 Velocity{}; // until 4.2.2.0
    uint32_t Num_Properties{};
    std::vector<int32_t> Properties; // ->NiProperty // len=Num Properties
    NifBool32 Has_Bounding_Volume{}; // since 3.0, until 4.2.2.0
    BoundingVolume Bounding_Volume{}; // if Has Bounding Volume, since 3.0, until 4.2.2.0
};

// NiNode : NiAVObject
struct NiNode {
    // binary layout = NiAVObject fields, then:
    uint32_t Num_Children{};
    std::vector<int32_t> Children; // ->NiAVObject // len=Num Children
    uint32_t Num_Effects{};
    std::vector<int32_t> Effects; // ->NiDynamicEffect // len=Num Effects
};

// NiBSAnimationNode : NiNode
struct NiBSAnimationNode {
    // binary layout = NiNode fields, then:
    // no additional fields beyond parent
};

// NiGeometry : NiAVObject
struct NiGeometry {
    // binary layout = NiAVObject fields, then:
    int32_t Data{}; // ->NiGeometryData
    int32_t Skin_Instance{}; // ->NiSkinInstance, since 3.3.0.13
};

// NiTriBasedGeom : NiGeometry
struct NiTriBasedGeom {
    // binary layout = NiGeometry fields, then:
    // no additional fields beyond parent
};

// NiTriShape : NiTriBasedGeom
struct NiTriShape {
    // binary layout = NiTriBasedGeom fields, then:
    // no additional fields beyond parent
};

// NiTriStrips : NiTriBasedGeom
struct NiTriStrips {
    // binary layout = NiTriBasedGeom fields, then:
    // no additional fields beyond parent
};

// NiGeometryData : NiObject
struct NiGeometryData {
    // binary layout = NiObject fields, then:  (TES3 / <=4.0.0.2)
    uint16_t Num_Vertices{};
    NifBool32 Has_Vertices{};
    std::vector<Vector3> Vertices; // if Has_Vertices; len=Num_Vertices
    NifBool32 Has_Normals{};
    std::vector<Vector3> Normals; // if Has_Normals; len=Num_Vertices
    NiBound Bounding_Sphere{};
    NifBool32 Has_Vertex_Colors{};
    std::vector<Color4> Vertex_Colors; // if Has_Vertex_Colors; len=Num_Vertices
    NiGeometryDataFlags Data_Flags{}; // until 4.2.2.0; num UV sets = flags & 63
    NifBool32 Has_UV{}; // until 4.0.0.2
    // UV sets: (Has_UV ? 1 : (Data_Flags & 63)) groups of Num_Vertices TexCoords
    std::vector<TexCoord> UV_Sets;
};

// NiTriBasedGeomData : NiGeometryData
struct NiTriBasedGeomData {
    // binary layout = NiGeometryData fields, then:
    uint16_t Num_Triangles{};
};

// NiTriShapeData : NiTriBasedGeomData
struct NiTriShapeData {
    // binary layout = NiTriBasedGeomData fields, then:
    uint32_t Num_Triangle_Points{};
    std::vector<Triangle> Triangles; // until 10.0.1.2 // len=Num Triangles
    uint16_t Num_Match_Groups{}; // since 3.1
    std::vector<MatchGroup> Match_Groups; // since 3.1 // len=Num Match Groups
};

// NiTriStripsData : NiTriBasedGeomData
struct NiTriStripsData {
    // binary layout = NiTriBasedGeomData fields, then:
    uint16_t Num_Strips = 1;
    std::vector<uint16_t> Strip_Lengths; // len=Num Strips
    std::vector<uint16_t> Points; // until 10.0.1.2 // len=Num Strips
};

// NiProperty : NiObjectNET
struct NiProperty {
    // binary layout = NiObjectNET fields, then:
    // no additional fields beyond parent
};

// NiMaterialProperty : NiProperty
struct NiMaterialProperty {
    // binary layout = NiProperty fields, then:
    uint16_t Flags{}; // since 3.0, until 10.0.1.2
    Color3 Ambient_Color{};
    Color3 Diffuse_Color{};
    Color3 Specular_Color{};
    Color3 Emissive_Color{};
    float Glossiness = 10.0;
    float Alpha = 1.0;
    float Emissive_Mult = 1.0;
};

// NiTexturingProperty : NiProperty
struct NiTexturingProperty {
    // binary layout = NiProperty fields, then:
    uint16_t Flags{}; // until 10.0.1.2
    ApplyMode Apply_Mode{}; // since 3.3.0.13, until 20.1.0.1
    uint32_t Texture_Count = 7;
    NifBool32 Has_Base_Texture{};
    TexDesc Base_Texture{}; // if Has Base Texture
    NifBool32 Has_Dark_Texture{};
    TexDesc Dark_Texture{}; // if Has Dark Texture
    NifBool32 Has_Detail_Texture{};
    TexDesc Detail_Texture{}; // if Has Detail Texture
    NifBool32 Has_Gloss_Texture{};
    TexDesc Gloss_Texture{}; // if Has Gloss Texture
    NifBool32 Has_Glow_Texture{};
    TexDesc Glow_Texture{}; // if Has Glow Texture
    NifBool32 Has_Bump_Map_Texture{}; // if Texture Count #GT# 5, since 3.3.0.13
    TexDesc Bump_Map_Texture{}; // if Has Bump Map Texture, since 3.3.0.13
    float Bump_Map_Luma_Scale{}; // if Has Bump Map Texture, since 3.3.0.13
    float Bump_Map_Luma_Offset{}; // if Has Bump Map Texture, since 3.3.0.13
    Matrix22 Bump_Map_Matrix{}; // if Has Bump Map Texture, since 3.3.0.13
    NifBool32 Has_Decal_0_Texture{}; // if Texture Count #GT# 6, until 20.2.0.4
    TexDesc Decal_0_Texture{}; // if Has Decal 0 Texture
    NifBool32 Has_Decal_1_Texture{}; // if Texture Count #GT# 7, until 20.2.0.4
    TexDesc Decal_1_Texture{}; // if Has Decal 1 Texture
    NifBool32 Has_Decal_2_Texture{}; // if Texture Count #GT# 8, until 20.2.0.4
    TexDesc Decal_2_Texture{}; // if Has Decal 2 Texture
    NifBool32 Has_Decal_3_Texture{}; // if Texture Count #GT# 9, until 20.2.0.4
    TexDesc Decal_3_Texture{}; // if Has Decal 3 Texture
};

// NiSourceTexture : NiTexture
struct NiSourceTexture {
    // binary layout = NiTexture fields, then:
    uint8_t Use_External{};
    uint8_t Use_Internal{}; // if Use External == 0, until 10.0.1.3
    std::string File_Name{}; // if Use External == 1
    int32_t Pixel_Data{}; // ->NiPixelFormat, if Use External == 0 #AND# Use Internal == 1, until 10.0.1.3
    FormatPrefs Format_Prefs{};
    uint8_t Is_Static{};
};

// NiAlphaProperty : NiProperty
struct NiAlphaProperty {
    // binary layout = NiProperty fields, then:
    AlphaFlags Flags{};
    uint8_t Threshold{};
};

// NiVertexColorProperty : NiProperty
struct NiVertexColorProperty {
    // binary layout = NiProperty fields, then:
    VertexColorFlags Flags{};
    SourceVertexMode Vertex_Mode{}; // until 20.0.0.5
    LightingMode Lighting_Mode{}; // until 20.0.0.5
};

// NiZBufferProperty : NiProperty
struct NiZBufferProperty {
    // binary layout = NiProperty fields, then:
    ZBufferFlags Flags{};
};

// NiStencilProperty : NiProperty
struct NiStencilProperty {
    // binary layout = NiProperty fields, then:
    uint16_t Flags{}; // until 10.0.1.2
    uint8_t Stencil_Enabled{}; // until 20.0.0.5
    StencilTestFunc Stencil_Function{}; // until 20.0.0.5
    uint32_t Stencil_Ref{}; // until 20.0.0.5
    uint32_t Stencil_Mask{}; // until 20.0.0.5
    StencilAction Fail_Action{}; // until 20.0.0.5
    StencilAction Z_Fail_Action{}; // until 20.0.0.5
    StencilAction Pass_Action{}; // until 20.0.0.5
    StencilDrawMode Draw_Mode{}; // until 20.0.0.5
};

// NiSpecularProperty : NiProperty
struct NiSpecularProperty {
    // binary layout = NiProperty fields, then:
    SpecularFlags Flags{};
};

// NiWireframeProperty : NiProperty
struct NiWireframeProperty {
    // binary layout = NiProperty fields, then:
    WireframeFlags Flags{};
};

// NiExtraData : NiObject
struct NiExtraData {
    // binary layout = NiObject fields, then:
    int32_t Next_Extra_Data{}; // ->NiExtraData, until 4.2.2.0
    uint32_t Num_Bytes{}; // since 4.0.0.0, until 4.2.2.0
};

// NiStringExtraData : NiExtraData
struct NiStringExtraData {
    // binary layout = NiExtraData fields, then:
    std::string String_Data{}; // since 4.0.0.0
};

// NiTextKeyExtraData : NiExtraData
struct NiTextKeyExtraData {
    // binary layout = NiExtraData fields, then:
    uint32_t Num_Text_Keys{};
    std::vector<Key> Text_Keys; // ->string // len=Num Text Keys
};

// NiFloatExtraData : NiExtraData
struct NiFloatExtraData {
    // binary layout = NiExtraData fields, then:
    float Float_Data{};
};

// NiIntegerExtraData : NiExtraData
struct NiIntegerExtraData {
    // binary layout = NiExtraData fields, then:
    uint32_t Integer_Data{};
};

// NiBinaryExtraData : NiExtraData
struct NiBinaryExtraData {
    // binary layout = NiExtraData fields, then:
    ByteArray Binary_Data{};
};

// NiSkinInstance : NiObject
struct NiSkinInstance {
    // binary layout = NiObject fields, then:
    int32_t Data{}; // ->NiSkinData
    int32_t Skeleton_Root{}; // ->NiNode
    uint32_t Num_Bones{};
    std::vector<int32_t> Bones; // ->NiNode // len=Num Bones
};

// NiSkinData : NiObject
struct NiSkinData {
    // binary layout = NiObject fields, then:
    NiTransform Skin_Transform{};
    uint32_t Num_Bones{};
    int32_t Skin_Partition{}; // ->NiSkinPartition, since 4.0.0.2, until 10.1.0.0
    std::vector<BoneData> Bone_List; // len=Num Bones
};

// NiSkinPartition : NiObject
struct NiSkinPartition {
    // binary layout = NiObject fields, then:
    uint32_t Num_Partitions{};
    std::vector<SkinPartition> Partitions; // len=Num Partitions
};

// NiTimeController : NiObject
struct NiTimeController {
    // binary layout = NiObject fields, then:
    int32_t Next_Controller{}; // ->NiTimeController
    TimeControllerFlags Flags{};
    float Frequency = 1.0;
    float Phase{};
    float Start_Time{};
    float Stop_Time{};
    int32_t Target{}; // ->NiObjectNET, since 3.3.0.13
};

// NiKeyframeController : NiSingleInterpController
struct NiKeyframeController {
    // binary layout = NiSingleInterpController fields, then:
    int32_t Data{}; // ->NiKeyframeData, until 10.1.0.103
};

// NiKeyframeData : NiObject
struct NiKeyframeData {
    // binary layout = NiObject fields, then:
    uint32_t Num_Rotation_Keys{};
    KeyType Rotation_Type{}; // if Num Rotation Keys != 0
    std::vector<QuatKey> Quaternion_Keys; // ->Quaternion, if Rotation Type != 4 // len=Num Rotation Keys
    float Order{}; // if Rotation Type == 4, until 10.1.0.0
    std::array<KeyGroup, 3> XYZ_Rotations{}; // ->float, if Rotation Type == 4
    KeyGroup Translations{}; // ->Vector3
    KeyGroup Scales{}; // ->float
};

// NiUVController : NiTimeController
struct NiUVController {
    // binary layout = NiTimeController fields, then:
    uint16_t Texture_Set{};
    int32_t Data{}; // ->NiUVData
};

// NiUVData : NiObject
struct NiUVData {
    // binary layout = NiObject fields, then:
    std::array<KeyGroup, 4> UV_Groups{}; // ->float
};

// NiGeomMorpherController : NiInterpController
struct NiGeomMorpherController {
    // binary layout = NiInterpController fields, then:
    int32_t Data{}; // ->NiMorphData
    uint8_t Always_Update{}; // since 4.0.0.2
};

// NiMorphData : NiObject
struct NiMorphData {
    // binary layout = NiObject fields, then:
    uint32_t Num_Morphs{};
    uint32_t Num_Vertices{};
    uint8_t Relative_Targets{};
    std::vector<Morph> Morphs; // len=Num Morphs
};

// RootCollisionNode : NiNode
struct RootCollisionNode {
    // binary layout = NiNode fields, then:
    // no additional fields beyond parent
};

// AvoidNode : NiNode
struct AvoidNode {
    // binary layout = NiNode fields, then:
    // no additional fields beyond parent
};

// NiCollisionObject : NiObject
struct NiCollisionObject {
    // binary layout = NiObject fields, then:
    int32_t Target{}; // ->NiAVObject
};

// NiPixelData : NiPixelFormat
struct NiPixelData {
    // binary layout = NiPixelFormat fields, then:
    int32_t Palette{}; // ->NiPalette
    uint32_t Num_Mipmaps{};
    uint32_t Bytes_Per_Pixel{};
    std::vector<MipMap> Mipmaps; // len=Num Mipmaps
    uint32_t Num_Pixels{};
    std::vector<uint8_t> Pixel_Data; // until 10.4.0.1 // len=Num Pixels
};

// NiPalette : NiObject
struct NiPalette {
    // binary layout = NiObject fields, then:
    uint8_t Has_Alpha{};
    uint32_t Num_Entries = 256;
    std::array<ByteColor4, 16> Palette{}; // if Num Entries == 16
};

// NiTexture : NiObjectNET
struct NiTexture {
    // binary layout = NiObjectNET fields, then:
    // no additional fields beyond parent
};

// ===========================================================================
// BlockKind
// ===========================================================================
enum class BlockKind : uint16_t {
    Unknown = 0,
    NiObject,
    NiObjectNET,
    NiAVObject,
    NiNode,
    NiBSAnimationNode,
    NiGeometry,
    NiTriBasedGeom,
    NiTriShape,
    NiTriStrips,
    NiGeometryData,
    NiTriBasedGeomData,
    NiTriShapeData,
    NiTriStripsData,
    NiProperty,
    NiMaterialProperty,
    NiTexturingProperty,
    NiSourceTexture,
    NiAlphaProperty,
    NiVertexColorProperty,
    NiZBufferProperty,
    NiStencilProperty,
    NiSpecularProperty,
    NiWireframeProperty,
    NiExtraData,
    NiStringExtraData,
    NiTextKeyExtraData,
    NiFloatExtraData,
    NiIntegerExtraData,
    NiBinaryExtraData,
    NiSkinInstance,
    NiSkinData,
    NiSkinPartition,
    NiTimeController,
    NiKeyframeController,
    NiKeyframeData,
    NiUVController,
    NiUVData,
    NiGeomMorpherController,
    NiMorphData,
    RootCollisionNode,
    AvoidNode,
    NiCollisionObject,
    NiPixelData,
    NiPalette,
    NiTexture,
};

inline BlockKind block_kind_from_name(const std::string& n) {
    if (n == "NiObject") return BlockKind::NiObject;
    if (n == "NiObjectNET") return BlockKind::NiObjectNET;
    if (n == "NiAVObject") return BlockKind::NiAVObject;
    if (n == "NiNode") return BlockKind::NiNode;
    if (n == "NiBSAnimationNode") return BlockKind::NiBSAnimationNode;
    if (n == "NiGeometry") return BlockKind::NiGeometry;
    if (n == "NiTriBasedGeom") return BlockKind::NiTriBasedGeom;
    if (n == "NiTriShape") return BlockKind::NiTriShape;
    if (n == "NiTriStrips") return BlockKind::NiTriStrips;
    if (n == "NiGeometryData") return BlockKind::NiGeometryData;
    if (n == "NiTriBasedGeomData") return BlockKind::NiTriBasedGeomData;
    if (n == "NiTriShapeData") return BlockKind::NiTriShapeData;
    if (n == "NiTriStripsData") return BlockKind::NiTriStripsData;
    if (n == "NiProperty") return BlockKind::NiProperty;
    if (n == "NiMaterialProperty") return BlockKind::NiMaterialProperty;
    if (n == "NiTexturingProperty") return BlockKind::NiTexturingProperty;
    if (n == "NiSourceTexture") return BlockKind::NiSourceTexture;
    if (n == "NiAlphaProperty") return BlockKind::NiAlphaProperty;
    if (n == "NiVertexColorProperty") return BlockKind::NiVertexColorProperty;
    if (n == "NiZBufferProperty") return BlockKind::NiZBufferProperty;
    if (n == "NiStencilProperty") return BlockKind::NiStencilProperty;
    if (n == "NiSpecularProperty") return BlockKind::NiSpecularProperty;
    if (n == "NiWireframeProperty") return BlockKind::NiWireframeProperty;
    if (n == "NiExtraData") return BlockKind::NiExtraData;
    if (n == "NiStringExtraData") return BlockKind::NiStringExtraData;
    if (n == "NiTextKeyExtraData") return BlockKind::NiTextKeyExtraData;
    if (n == "NiFloatExtraData") return BlockKind::NiFloatExtraData;
    if (n == "NiIntegerExtraData") return BlockKind::NiIntegerExtraData;
    if (n == "NiBinaryExtraData") return BlockKind::NiBinaryExtraData;
    if (n == "NiSkinInstance") return BlockKind::NiSkinInstance;
    if (n == "NiSkinData") return BlockKind::NiSkinData;
    if (n == "NiSkinPartition") return BlockKind::NiSkinPartition;
    if (n == "NiTimeController") return BlockKind::NiTimeController;
    if (n == "NiKeyframeController") return BlockKind::NiKeyframeController;
    if (n == "NiKeyframeData") return BlockKind::NiKeyframeData;
    if (n == "NiUVController") return BlockKind::NiUVController;
    if (n == "NiUVData") return BlockKind::NiUVData;
    if (n == "NiGeomMorpherController") return BlockKind::NiGeomMorpherController;
    if (n == "NiMorphData") return BlockKind::NiMorphData;
    if (n == "RootCollisionNode") return BlockKind::RootCollisionNode;
    if (n == "AvoidNode") return BlockKind::AvoidNode;
    if (n == "NiCollisionObject") return BlockKind::NiCollisionObject;
    if (n == "NiPixelData") return BlockKind::NiPixelData;
    if (n == "NiPalette") return BlockKind::NiPalette;
    if (n == "NiTexture") return BlockKind::NiTexture;
    return BlockKind::Unknown;
}

} // namespace sunder::nif
