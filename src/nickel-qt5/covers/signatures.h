#pragma once
#include "../../common/covers/signature.h"

// Qt5 ARM Thumb functions. Offsets are bytes from the start of each body.
// The digest includes every instruction and literal except references whose
// destinations are checked by matchesCode before hashing.
static constexpr unsigned gridVolumeOffset = 16;

namespace coverCode {
using nfx::CodeReference;
template<typename T, size_t N> constexpr size_t count(const T (&)[N]) { return N; }

static constexpr CodeReference setterCalls[] = {
    {20, "_ZNK8QVariant11toByteArrayEv"},
    {40, "_ZN10QArrayData10deallocateEPS_jj"},
};
static constexpr CoverSignature setId = {
    "_ZN7Content5setIdERK8QVariant",
    {80, 0, 0, "cd6d449e4e62df60e60dd0b7b98302112072ca6a32a03598008b1b3169a1f673",
     setterCalls, count(setterCalls), nullptr, 0},
    nullptr, nullptr
};
static constexpr CoverSignature setImageId = {
    "_ZN7Content10setImageIdERK8QVariant",
    {80, 0, 0, "1ba1c655f36f6aa48f1a14ba2b30d4dd1e739238ed004e4592ce3ee2c74e9832",
     setterCalls, count(setterCalls), nullptr, 0},
    nullptr, nullptr
};

static constexpr CodeReference pathCalls[] = {
    {22, "_ZNK7Content10getImageIdEv"},
    {28, "_ZNK7Content10isExternalEv"},
    {46, "_ZN5ImageC1ERK6DeviceRK7QStringS5_b"},
    {60, "_ZN10QArrayData10deallocateEPS_jj"},
    {68, "_ZNK5Image11getFileNameEv"},
    {74, "_ZN5ImageD1Ev"},
    {120, "_ZN5ImageD1Ev"},
    {124, "__cxa_end_cleanup"},
    {130, "_ZN7QStringD1Ev"},
    {134, "__cxa_end_cleanup"},
};
static constexpr CoverSignature path = {
    "_ZN5Image11getFileNameERK6DeviceRK6VolumeRK7QString",
    {138, 0, 0, "8a119e6357d0d91f0f51a6d1d11d7ceea119ee690c17dc28d39e7c295bcd8254",
     pathCalls, count(pathCalls), nullptr, 0},
    nullptr
};

static constexpr CodeReference parseCalls[] = {
    {120, "_ZNK8QVariant8toStringEv"},
    {132, "_ZN8QVariantC1ERK7QString"},
    {140, "_ZN7Content10setImageIdERK8QVariant"},
    {146, "_ZN8QVariantD1Ev"},
    {162, "_ZN10QArrayData10deallocateEPS_jj"},
    {180, "_ZN10QArrayData10deallocateEPS_jj"},
    {186, "_ZNK12QMapNodeBase8nextNodeEv"},
    {242, "_ZeqRK7QStringS1_"},
    {254, "_ZeqRK7QStringS1_"},
    {272, "_ZNK8QVariant6toListEv"},
    {288, "_ZN5QListI8QVariantED1Ev"},
    {372, "_ZN6Volume12setAttributeERK7QStringRK8QVariant"},
    {384, "_ZN10ContentUrlC1Ev"},
    {390, "_ZNK6Volume17isInternetArchiveEv"},
    {412, "_ZN8QVariantC1ERK10QByteArray"},
    {420, "_ZN7Content11setMimeTypeERK8QVariant"},
    {426, "_ZN8QVariantD1Ev"},
    {446, "_ZNK10ContentUrl11downloadUrlEv"},
    {466, "_ZN8QVariantC1Eb"},
    {474, "_ZN6Volume17setHasDownloadUrlERK8QVariant"},
    {480, "_ZN8QVariantD1Ev"},
    {486, "_ZN7QStringD1Ev"},
    {492, "_ZNK10ContentUrl8byteSizeEv"},
    {506, "_ZN8QVariantC1Ex"},
    {514, "_ZN6Volume11setEpubSizeERK8QVariant"},
    {520, "_ZN8QVariantD1Ev"},
    {526, "_ZNK10ContentUrl8epubTypeEv"},
    {534, "_ZN7Content11setEpubTypeE8EpubType"},
    {552, "_ZNK10ContentUrl11downloadUrlEv"},
    {574, "_ZN7QStringD1Ev"},
    {584, "_ZN10ContentUrlC1Ev"},
    {590, "_ZNK6Volume17isInternetArchiveEv"},
    {606, "_ZN13LibraryParser15parseAndPickUrlERK5QListI8QVariantE14ContentUrlType"},
    {700, "_ZN10ContentUrlD1Ev"},
    {712, "_ZNK10ContentUrl11downloadUrlEv"},
    {732, "_ZN8QVariantC1Eb"},
    {740, "_ZN6Volume24setHasRedirectPreviewUrlERK8QVariant"},
    {746, "_ZN8QVariantD1Ev"},
    {752, "_ZN7QStringD1Ev"},
    {758, "_ZNK10ContentUrl8byteSizeEv"},
    {772, "_ZN8QVariantC1Ex"},
    {780, "_ZN6Volume14setPreviewSizeERK8QVariant"},
    {786, "_ZN8QVariantD1Ev"},
    {804, "_ZNK10ContentUrl11downloadUrlEv"},
    {826, "_ZN7QStringD1Ev"},
    {832, "_ZN10ContentUrlD1Ev"},
    {838, "_ZN10ContentUrlD1Ev"},
    {844, "_ZN5QListI8QVariantED1Ev"},
    {872, "_ZN8QVariantC1ERK10QByteArray"},
    {880, "_ZN7Content11setMimeTypeERK8QVariant"},
    {890, "_ZN8QVariantD1Ev"},
    {900, "_ZN13LibraryParser15parseAndPickUrlERK5QListI8QVariantE14ContentUrlType"},
    {994, "_ZN10ContentUrlD1Ev"},
    {1010, "_ZN13LibraryParser15parseAndPickUrlERK5QListI8QVariantE14ContentUrlType"},
    {1104, "_ZN10ContentUrlD1Ev"},
    {1120, "_ZN7QStringD1Ev"},
    {1126, "_ZN10ContentUrlD1Ev"},
    {1132, "_ZN5QListI8QVariantED1Ev"},
    {1138, "_ZN6VolumeD1Ev"},
    {1142, "__cxa_end_cleanup"},
    {1150, "_ZN8QVariantD1Ev"},
    {1158, "_ZN8QVariantD1Ev"},
    {1164, "_ZN10ContentUrlD1Ev"},
    {1172, "_ZN8QVariantD1Ev"},
    {1178, "_ZN7QStringD1Ev"},
    {1192, "_ZN8QVariantD1Ev"},
    {1200, "_ZN7QStringD1Ev"},
    {1206, "_ZN7QStringD1Ev"},
    {1218, "_ZN8QVariantD1Ev"},
};
static constexpr CodeReference parseData[] = {
    {1232, "_ZTV6Volume"},
    {1236, "_ZN9QListData11shared_nullE"},
    {1244, "ATTRIBUTE_METADATA_COVER_IMAGE_ID"},
    {1248, "MIME_TYPE_EPUB"},
    {1252, "MIME_TYPE_KOBO_EPUB"},
};
static constexpr nfx::RelativeLiteral parseLiterals[] = {
    {1240, 106},
};
static constexpr nfx::LocalBlock parseBlock = {
    "_ZGVZN7HasNullI8WordListE4nullEvE7nullObj", "_ZN12ReadingState11_attributesE",
    976, 320, 312, parseLiterals, count(parseLiterals)
};
static constexpr CoverSignature parse = {
    "_ZN13LibraryParser17parseBookMetadataEbRK6VolumeRK4QMapI7QString8QVariantEPS4_S9_",
    {1256, 1228, 24, "22c2ceb7373ea327b62286187b8632d5e980c0db5292f839e95c2fd2f44a98cb",
     parseCalls, count(parseCalls), parseData, count(parseData)},
    &parseBlock
};

static constexpr CodeReference retrieveCalls[] = {
    {28, "_ZNK7Content10getImageIdEv"},
    {36, "_ZNK7Content10isExternalEv"},
    {56, "_ZN5ImageC1ERK6DeviceRK7QStringS5_b"},
    {72, "_ZN10QArrayData10deallocateEPS_jj"},
    {84, "_ZN5Image5imageEv"},
    {90, "_ZNK6QImage6isNullEv"},
    {114, "_ZN13ImageProvider17handleBundledUserERK6DeviceRK6Volume"},
    {128, "_ZN6QImageD1Ev"},
    {134, "_ZNK6QImage6isNullEv"},
    {140, "_ZN10ImageCache14sharedInstanceEv"},
    {150, "_ZN5Image11sizeForTypeERKS_"},
    {162, "_ZN10ImageCache8getImageERK5ImageRK5QSize"},
    {168, "_ZNK6QImage6isNullEv"},
    {200, "__dynamic_cast"},
    {224, "_ZN13ImageProvider12invokeMethodERK6DeviceRK6VolumeRK7QStringP16InternetProviderP7QObject"},
    {230, "_ZN6QImageC1Ev"},
    {236, "_ZN6QImageD1Ev"},
    {244, "_ZN12QPaintDeviceC2Ev"},
    {268, "_ZN6QImageD1Ev"},
    {274, "_ZN5ImageD1Ev"},
    {320, "_ZN12QPaintDeviceC2Ev"},
    {346, "_ZN6QImageD1Ev"},
    {352, "_ZN6QImageD1Ev"},
    {358, "_ZN5ImageD1Ev"},
    {362, "__cxa_end_cleanup"},
    {372, "_ZN7QStringD1Ev"},
    {376, "__cxa_end_cleanup"},
};
static constexpr CodeReference retrieveData[] = {
    {384, "_ZTI7QObject"},
    {388, "_ZTI13ImageReceiver"},
    {392, "_ZTV6QImage"},
};
static constexpr CoverSignature retrieve = {
    "_ZN13ImageProvider13retrieveImageERK6DeviceRK6VolumeRK7QStringP16InternetProviderP13ImageReceiver",
    {396, 380, 38, "53fb6aa01a70619ab3731b33f3953d449462ed25adfd51a1d62816ef1926736f",
     retrieveCalls, count(retrieveCalls), retrieveData, count(retrieveData)},
    nullptr
};

static constexpr CodeReference imageIdCalls[] = {
    {48, "strlen"},
    {58, "_ZN7QString15fromUtf8_helperEPKci"},
    {82, "_ZN7QString15fromUtf8_helperEPKci"},
};
static constexpr CoverSignature imageId = {
    "_ZNK7Content10getImageIdEv",
    {90, 0, 0, "c08ac99d7a02ff6050ee20914a5de5484ec316eaac5284657bd581159f9e446b",
     imageIdCalls, count(imageIdCalls), nullptr, 0},
    nullptr
};

static constexpr CodeReference userIdCalls[] = {
    {48, "strlen"},
    {58, "_ZN7QString15fromUtf8_helperEPKci"},
    {82, "_ZN7QString15fromUtf8_helperEPKci"},
};
static constexpr CoverSignature userId = {
    "_ZNK7Content9getUserIDEv",
    {90, 0, 0, "5b530efe23c4667f234ec9a83c1de50b0c70481a66481acd8e4e7476e51de16f",
     userIdCalls, count(userIdCalls), nullptr, 0},
    nullptr
};

static constexpr CodeReference deviceCalls[] = {
    {10, "_ZN6Device23getCurrentDeviceMutableEv", nfx::Branch::Tail},
};
static constexpr CoverSignature device = {
    "_ZN6Device16getCurrentDeviceEv",
    {14, 0, 0, "8aee98ab5c3322be20d30a03ad758f3a40ea63844a6033e539ee16ec0c0033ba",
     deviceCalls, count(deviceCalls), nullptr, 0},
    nullptr
};

static constexpr CodeReference bookIdCalls[] = {
    {48, "strlen"},
    {58, "_ZN7QString15fromUtf8_helperEPKci"},
    {82, "_ZN7QString15fromUtf8_helperEPKci"},
};
static constexpr CoverSignature bookId = {
    "_ZNK7Content5getIdEv",
    {90, 0, 0, "cbbcd13a94fa81e7530b167b7460083f2d85c3309514c8971d0df78d1e08b518",
     bookIdCalls, count(bookIdCalls), nullptr, 0},
    nullptr
};

static constexpr CodeReference workerCalls[] = {
    {14, "_ZNK6QImage6isNullEv"},
    {32, "_ZNK7Content13getImageIdRawEv"},
    {46, "_ZNK7Content10getImageIdEv"},
    {74, "_ZN5ImageC1ERK6DeviceRK7QStringS5_b"},
    {78, "_ZN10ImageCache14sharedInstanceEv"},
    {94, "_ZN5Image11sizeForTypeERK6DeviceRK7QString"},
    {102, "_ZN5Image11generateKeyERKS_RK5QSize"},
    {112, "_ZN10ImageCache10storeImageERK6QImagej"},
    {124, "_ZN11ImageWorker10imageReadyERK6QImageRK7QStringS5_"},
    {130, "_ZN11ImageWorker4doneEv"},
    {136, "_ZN5ImageD1Ev"},
    {150, "_ZN10QArrayData10deallocateEPS_jj"},
    {162, "_ZNK7Content5getIdEv"},
    {170, "_ZN11ImageWorker19imageDownloadFailedEv"},
    {214, "_ZN7QStringD1Ev"},
    {218, "__cxa_end_cleanup"},
    {224, "_ZN5ImageD1Ev"},
};
static constexpr CoverSignature worker = {
    "_ZN11ImageWorker12provideImageERK6QImage",
    {230, 0, 0, "9aeb4bb144ea5229ef9b725f8bd70b925a0a7083acb49aff8975384aa80fd6cb",
     workerCalls, count(workerCalls), nullptr, 0},
    nullptr
};

static constexpr CodeReference generateCalls[] = {
    {120, "_ZN6QMutex4lockEv"},
    {132, "_ZNK5QHashI5QPairI6Device6VolumeE15QHashDummyValueE8findNodeERKS3_Pj"},
    {174, "_ZN6QMutex6unlockEv"},
    {180, "_ZN6VolumeD1Ev"},
    {238, "_ZN10QArrayData10deallocateEPS_jj"},
    {256, "_ZN10QArrayData10deallocateEPS_jj"},
    {274, "_ZN10QArrayData10deallocateEPS_jj"},
    {292, "_ZN10QArrayData10deallocateEPS_jj"},
    {310, "_ZN10QArrayData10deallocateEPS_jj"},
    {328, "_ZN10QArrayData10deallocateEPS_jj"},
    {346, "_ZN10QArrayData10deallocateEPS_jj"},
    {364, "_ZN10QArrayData10deallocateEPS_jj"},
    {382, "_ZN10QArrayData10deallocateEPS_jj"},
    {400, "_ZN10QArrayData10deallocateEPS_jj"},
    {418, "_ZN10QArrayData10deallocateEPS_jj"},
    {436, "_ZN10QArrayData10deallocateEPS_jj"},
    {454, "_ZN10QArrayData10deallocateEPS_jj"},
    {460, "_ZdlPv"},
    {586, "_ZNK7Content10getImageIdEv"},
    {592, "_ZNK7Content10isExternalEv"},
    {606, "_ZN5ImageC1ERK6DeviceRK7QStringS5_b"},
    {622, "_ZN10QArrayData10deallocateEPS_jj"},
    {634, "_ZN5Image25generateOneThumbnailImageERK6QImageRKS_b"},
    {642, "_ZN5ImageD1Ev"},
    {700, "_ZN10QArrayData10deallocateEPS_jj"},
    {1226, "_ZN6QMutex4lockEv"},
    {1340, "_ZN9QHashData13detach_helperEPFvPNS_4NodeEPvEPFvS1_Eii"},
    {1416, "_ZNK5QHashI5QPairI6Device6VolumeE15QHashDummyValueE8findNodeERKS3_Pj"},
    {1462, "_ZNK6DeviceeqERKS_"},
    {1484, "_ZN6VolumeD1Ev"},
    {1554, "_ZN10QArrayData10deallocateEPS_jj"},
    {1574, "_ZN10QArrayData10deallocateEPS_jj"},
    {1594, "_ZN10QArrayData10deallocateEPS_jj"},
    {1614, "_ZN10QArrayData10deallocateEPS_jj"},
    {1634, "_ZN10QArrayData10deallocateEPS_jj"},
    {1654, "_ZN10QArrayData10deallocateEPS_jj"},
    {1674, "_ZN10QArrayData10deallocateEPS_jj"},
    {1694, "_ZN10QArrayData10deallocateEPS_jj"},
    {1714, "_ZN10QArrayData10deallocateEPS_jj"},
    {1734, "_ZN10QArrayData10deallocateEPS_jj"},
    {1752, "_ZN10QArrayData10deallocateEPS_jj"},
    {1770, "_ZN10QArrayData10deallocateEPS_jj"},
    {1788, "_ZN10QArrayData10deallocateEPS_jj"},
    {1794, "_ZdlPv"},
    {1804, "_ZN9QHashData8freeNodeEPv"},
    {1890, "_ZNK7Content7idBytesEv"},
    {1916, "memcmp"},
    {2462, "__cxa_begin_catch"},
    {2466, "__cxa_end_catch"},
    {2472, "_ZN6VolumeD1Ev"},
    {3018, "_ZdlPv"},
    {3024, "_ZN6QMutex6unlockEv"},
    {3062, "_ZN10QArrayData8allocateEjjj6QFlagsINS_16AllocationOptionEE"},
    {3130, "_ZN9QHashData6rehashEi"},
    {3162, "_ZN9QHashData13detach_helperEPFvPNS_4NodeEPvEPFvS1_Eii"},
    {3184, "_ZN9QHashData11free_helperEPFvPNS_4NodeEE"},
    {3208, "_ZNK5QHashI5QPairI6Device6VolumeE15QHashDummyValueE8findNodeERKS3_Pj"},
    {3242, "_ZN10QArrayData8allocateEjjj6QFlagsINS_16AllocationOptionEE"},
    {3360, "_ZN10QArrayData10deallocateEPS_jj"},
    {3378, "_ZN10QArrayData10deallocateEPS_jj"},
    {3396, "_ZN10QArrayData10deallocateEPS_jj"},
    {3414, "_ZN10QArrayData10deallocateEPS_jj"},
    {3432, "_ZN10QArrayData10deallocateEPS_jj"},
    {3450, "_ZN10QArrayData10deallocateEPS_jj"},
    {3468, "_ZN10QArrayData10deallocateEPS_jj"},
    {3486, "_ZN10QArrayData10deallocateEPS_jj"},
    {3504, "_ZN10QArrayData10deallocateEPS_jj"},
    {3522, "_ZN10QArrayData10deallocateEPS_jj"},
    {3540, "_ZN10QArrayData10deallocateEPS_jj"},
    {3558, "_ZN10QArrayData10deallocateEPS_jj"},
    {3576, "_ZN10QArrayData10deallocateEPS_jj"},
    {3586, "_ZN9QHashData11free_helperEPFvPNS_4NodeEE"},
    {3638, "_ZN10QArrayData10deallocateEPS_jj"},
    {3676, "_ZN6VolumeD1Ev"},
    {3690, "_ZN28QExplicitlySharedDataPointerI13DevicePrivateED1Ev"},
    {3696, "_ZN6QMutex6unlockEv"},
    {3700, "__cxa_end_cleanup"},
    {3730, "_ZN5ImageD1Ev"},
    {3738, "_ZN7QVectorI7QStringED1Ev"},
    {3742, "__cxa_end_cleanup"},
    {3748, "_ZN7QStringD1Ev"},
    {3762, "_ZN6QMutex6unlockEv"},
    {3770, "_ZN6VolumeD1Ev"},
    {3784, "_ZN28QExplicitlySharedDataPointerI13DevicePrivateED1Ev"},
    {3788, "__cxa_end_cleanup"},
    {3804, "_ZN9QHashData12allocateNodeEi"},
    {3898, "_ZN9QHashData6rehashEi"},
    {3912, "_ZNK5QHashI5QPairI6Device6VolumeE15QHashDummyValueE8findNodeERKS3_Pj"},
};
static constexpr CodeReference generateData[] = {
    {2400, "_ZTV6Device"},
    {2404, "_ZTV6Volume"},
    {2424, "_ZN5QHashI5QPairI6Device6VolumeE15QHashDummyValueE11deleteNode2EPN9QHashData4NodeE"},
    {2428, "_ZN5QHashI5QPairI6Device6VolumeE15QHashDummyValueE13duplicateNodeEPN9QHashData4NodeEPv"},
    {3932, "_ZN5QHashI5QPairI6Device6VolumeE15QHashDummyValueE11deleteNode2EPN9QHashData4NodeE"},
    {3936, "_ZN5QHashI5QPairI6Device6VolumeE15QHashDummyValueE13duplicateNodeEPN9QHashData4NodeEPv"},
};
static constexpr nfx::RelativeLiteral generateLiterals[] = {
    {2408, 114},
    {2412, 146},
    {2416, 1226},
    {2420, 1302},
    {2432, 1354},
    {2436, 1402},
    {2440, 1416},
    {2444, 1430},
    {2448, 1446},
    {2452, 1448},
    {3940, 3174},
    {3944, 3194},
    {3948, 3208},
    {3952, 3222},
    {3956, 3884},
    {3960, 3912},
    {3964, 3924},
};
static constexpr nfx::LocalBlock generateBlock = {
    "_ZGVZN7HasNullI10GDriveUserE4nullEvE7nullObj", "_ZN13KoboPlusAsset11_attributesE",
    4, 128, 0, generateLiterals, count(generateLiterals)
};
static constexpr CoverSignature generate = {
    "_ZN5Image23generateThumbnailImagesERK6QImageRK6DeviceRK6VolumeRK7QVectorI7QStringE",
    {3968, 2396, 22, "81fae4a886315b20c564fd9d8fd1fcdffa8597a684d70a5a70bcaba6b01da0de",
     generateCalls, count(generateCalls), generateData, count(generateData)},
    &generateBlock
};

// Inside AsyncCoverImageWorker::onImageParsed, check the argument
// setup, the thumbnail call and the following completion signal.
static constexpr size_t workerSiteOffset = 0x2f2;
static constexpr CodeReference workerSiteCalls[] = {
    {8, "_ZN5Image23generateThumbnailImagesERK6QImageRK6DeviceRK6Volume"},
    {16, "_ZN21AsyncCoverImageWorker20coverForVolumeParsedERK6Volume"},
};
static constexpr size_t workerReturnOffset = workerSiteOffset + workerSiteCalls[0].offset + 4;
static constexpr CoverSignature workerSite = {
    "_ZN21AsyncCoverImageWorker13onImageParsedERK6VolumeRK6QImage",
    {20, 0, 0, "492c711293a3f63b3e55e2df4c73179e00b642c53db558b4dacea1d3eb50d9a5",
     workerSiteCalls, count(workerSiteCalls), nullptr, 0},
    nullptr
};

// This overload forwards the writer's result in r0. The worker passes
// its decoded image, device and volume in r0, r1 and r2 respectively.
static constexpr CodeReference thumbnailCalls[] = {
    {18, "_ZN5Image19imageTypesForDeviceERK6DeviceRK6Volume"},
    {30, generate.symbol},
    {74, "_ZN10QArrayData10deallocateEPS_jj"},
    {120, "_ZN10QArrayData10deallocateEPS_jj"},
    {174, "_ZN7QVectorI7QStringED1Ev"},
    {178, "__cxa_end_cleanup"},
};
static constexpr CoverSignature thumbnails = {
    "_ZN5Image23generateThumbnailImagesERK6QImageRK6DeviceRK6Volume",
    {184, 0, 0, "daac87cced6852beb490aa8f6379b9edeb89bdf1a7254481a486493360e1ff39",
     thumbnailCalls, count(thumbnailCalls), nullptr, 0},
    nullptr
};
// 4.38.23852 and 4.46.23852 have the same cache code with different PLT
// and GOT offsets. Verify the destinations as well as the instructions.
static constexpr CodeReference imageCacheCalls[] = {
    {14, "_ZN6QMutex4lockEv"},
    {28, "_ZN6QMutex6unlockEv"},
    {38, "_Znwj"},
    {44, "_ZN10ImageCacheC1Ev"},
    {52, "_ZN6QMutex6unlockEv"},
    {62, "_ZdlPv"},
    {66, "__cxa_end_cleanup"},
};
static constexpr CodeReference imageCacheData[] = {
    {76, "_ZN10ImageCache14_instanceMutexE"},
    {80, "_ZN10ImageCache9_INSTANCEE"},
};
static constexpr CoverSignature imageCache = {
    "_ZN10ImageCache14sharedInstanceEv",
    {84, 72, 12, "a32706d34af3af950caec17449c70b1635d76b1811394118f4ec133defee98a6",
     imageCacheCalls, count(imageCacheCalls), imageCacheData, count(imageCacheData)}, nullptr
};
static constexpr CodeReference purgeCalls[] = {
    {12, "_ZN14QReadWriteLock12lockForWriteEv"},
    {60, "_ZN9QHashData11free_helperEPFvPNS_4NodeEE"},
    {78, "_ZN14QReadWriteLock6unlockEv", nfx::Branch::Tail},
};
static constexpr CodeReference purgeData[] = {
    {120, "_ZN9QHashData11shared_nullE"},
    {124, "_ZN5QHashIjN6QCacheIj6QImageE4NodeEE11deleteNode2EPN9QHashData4NodeE"},
};
static constexpr CoverSignature purgeImages = {
    "_ZN10ImageCache5purgeEv",
    {128, 116, 24, "1219f307f5a2a1bdd0ac399efb6113cc8386ae0e0efcb80e121234d14462ef1f",
     purgeCalls, count(purgeCalls), purgeData, count(purgeData)}, nullptr
};
// Complete getter returning a reference to the volume in this view.
static constexpr CoverSignature viewVolume = {
    "_ZNK16VolumePixmapView9getVolumeEv", {14, 0, 0, "1b04f9b2ec7b4fd4fa4e472c501205d45f2908e821768935dd9570bb8394aad3",
     nullptr, 0, nullptr, 0}, nullptr
};
// Singleton lookup through the return of the initialized instance.
static constexpr CoverSignature plugManager = {
    "_ZN19PlugWorkflowManager14sharedInstanceEv", {26, 0, 0, "d63460a2704d31a6d708f4c4f69ecbb7c215a371c930d0730a14c553a5f36bcc",
     nullptr, 0, nullptr, 0}, nullptr
};
} // namespace coverCode

static constexpr CoverSignature coverSignatures[] = {
    coverCode::parse, coverCode::retrieve, coverCode::imageId, coverCode::userId,
    coverCode::device, coverCode::path, coverCode::bookId
};
static constexpr auto &gridWorkerSignature = coverCode::worker;
static constexpr auto &gridPathSignature = coverCode::path;
static constexpr auto &gridGeneratorSignature = coverCode::generate;
