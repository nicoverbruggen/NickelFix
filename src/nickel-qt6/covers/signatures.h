#pragma once
#include "../../common/covers/signature.h"

// ARM Thumb offsets are relative to the function entry. Hash all bytes
// except references whose destinations the shared matcher verifies.
static constexpr unsigned gridVolumeOffset = 24;
namespace coverCode {
using nfx::CodeReference;
using nfx::LiteralTarget;
using Kind = LiteralTarget::Kind;
template<typename T, size_t N> constexpr size_t count(const T (&)[N]) { return N; }

static constexpr CodeReference setterCalls[] = {
    {26, "_ZNK8QVariant11toByteArrayEv"},
    {118, "_ZN10QArrayData10deallocateEPS_ii"},
    {124, "__stack_chk_fail"},
    {130, "_ZN17QArrayDataPointerIcED1Ev"},
    {134, "__cxa_end_cleanup"},
};
static constexpr CodeReference setterData[] = {
    {144, "__stack_chk_guard"},
};
static constexpr LiteralTarget setterTargets[] = {
    {148, 98, Kind::Got},
};
static constexpr CoverSignature setId = {
    "_ZN7Content5setIdERK8QVariant",
    {152, 140, 12, "3beb4db3b4578b3b8a8b8856dd9532641ff9139fbe35c929d89228f52012654c",
     setterCalls, count(setterCalls), setterData, count(setterData),
     setterTargets, count(setterTargets)},
    nullptr, nullptr
};
static constexpr CoverSignature setImageId = {
    "_ZN7Content10setImageIdERK8QVariant",
    {152, 140, 12, "650b34df68a96e3ce0473e9b73cb70d1e11a50fd2d9b873d3f510551d39ff660",
     setterCalls, count(setterCalls), setterData, count(setterData),
     setterTargets, count(setterTargets)},
    nullptr, nullptr
};

static constexpr CodeReference pathCalls[] = {
    {38, "_ZNK7Content10getImageIdEv"},
    {44, "_ZNK7Content10isExternalEv"},
    {60, "_ZN5ImageC1ERK6DeviceRK7QStringS5_b"},
    {98, "_ZNK5Image11getFileNameEv"},
    {104, "_ZN5ImageD1Ev"},
    {142, "_ZN10QArrayData10deallocateEPS_ii"},
    {148, "__stack_chk_fail"},
    {154, "_ZN17QArrayDataPointerIDsED1Ev"},
    {158, "__cxa_end_cleanup"},
    {164, "_ZN5ImageD1Ev"},
    {168, "__cxa_end_cleanup"},
};
static constexpr CodeReference pathData[] = {
    {176, "__stack_chk_guard"},
};
static constexpr LiteralTarget pathTargets[] = {
    {180, 116, Kind::Got},
};
static constexpr CoverSignature path = {
    "_ZN5Image11getFileNameERK6DeviceRK6VolumeRK7QString",
    {184, 172, 24, "215c539154e65778fef6af7b8437a36c745a2547b2c88a027e9d3f7a25346630",
     pathCalls, count(pathCalls), pathData, count(pathData),
     pathTargets, count(pathTargets)},
    nullptr, nullptr
};

static constexpr CodeReference imageIdCalls[] = {
    {46, "_ZN7QString8fromUtf8E14QByteArrayView"},
    {76, "__stack_chk_fail"},
};
static constexpr CodeReference imageIdData[] = {
    {84, "__stack_chk_guard"},
};
static constexpr LiteralTarget imageIdTargets[] = {
    {88, 58, Kind::Got},
};
static constexpr CoverSignature imageId = {
    "_ZNK7Content10getImageIdEv",
    {92, 80, 12, "380b7cf6ce492f55c1474e7ffef53614408cecf69632d80f894f2a3a636d2748",
     imageIdCalls, count(imageIdCalls), imageIdData, count(imageIdData),
     imageIdTargets, count(imageIdTargets)},
    nullptr, nullptr
};

static constexpr CoverSignature userId = {
    "_ZNK7Content9getUserIDEv",
    {92, 80, 12, "78736ac9a59aecc0a1d82fab5bac6ce38235df8e659ecbc9af52af086b99e52c",
     imageIdCalls, count(imageIdCalls), imageIdData, count(imageIdData),
     imageIdTargets, count(imageIdTargets)},
    nullptr, nullptr
};

static constexpr CoverSignature bookId = {
    "_ZNK7Content5getIdERK7QString",
    {92, 80, 12, "40d24d7b978f7db7262b2b5c8eec7d94cc2505be7bef53f1f77ee2eb32e75049",
     imageIdCalls, count(imageIdCalls), imageIdData, count(imageIdData),
     imageIdTargets, count(imageIdTargets)},
    nullptr, nullptr
};

static constexpr CodeReference deviceCalls[] = {
    {0, "_ZN6Device23getCurrentDeviceMutableEv", nfx::Branch::Tail},
};
static constexpr CoverSignature device = {
    "_ZN6Device16getCurrentDeviceEv",
    {4, 0, 0, "df3f619804a92fdb4057192dc43dd748ea778adc52bc498ce80524c014b81119",
     deviceCalls, count(deviceCalls), nullptr, 0},
    nullptr, nullptr
};

static constexpr CodeReference providerCalls[] = {
    {28, "_ZNK6QImage6isNullEv"},
    {44, "_ZNK7Content13getImageIdRawEv"},
    {60, "_ZNK7Content10getImageIdEv"},
    {84, "_ZN5ImageC1ERK6DeviceRK7QStringS5_b"},
    {88, "_ZN10ImageCache14sharedInstanceEv"},
    {104, "_ZN5Image11sizeForTypeERK6DeviceRK7QString"},
    {112, "_ZN5Image11generateKeyERKS_RK5QSize"},
    {122, "_ZN10ImageCache10storeImageERK6QImagej"},
    {134, "_ZN11ImageWorker10imageReadyERK6QImageRK7QStringS5_"},
    {140, "_ZN11ImageWorker4doneEv"},
    {146, "_ZN5ImageD1Ev"},
    {218, "_ZNK7Content5getIdERK7QString"},
    {260, "_ZN10QArrayData10deallocateEPS_ii"},
    {294, "_ZN11ImageWorker19imageDownloadFailedEv", nfx::Branch::Tail},
    {304, "_ZN10QArrayData10deallocateEPS_ii"},
    {310, "__stack_chk_fail"},
    {318, "_ZN5ImageD1Ev"},
    {324, "_ZN17QArrayDataPointerIDsED1Ev"},
    {328, "__cxa_end_cleanup"},
    {334, "_ZN17QArrayDataPointerIDsED1Ev"},
    {338, "__cxa_end_cleanup"},
};
static constexpr CodeReference providerData[] = {
    {348, "__stack_chk_guard"},
};
static constexpr LiteralTarget providerTargets[] = {
    {352, 188, Kind::Got},
    {356, 274, Kind::Got},
};
static constexpr CoverSignature provider = {
    "_ZN11ImageWorker12provideImageERK6QImage",
    {360, 344, 14, "229900f0597eace0fd4be37c79ffa9d3f2dbdb1828af9249b9876a7ad69a8dd4",
     providerCalls, count(providerCalls), providerData, count(providerData),
     providerTargets, count(providerTargets)},
    nullptr, nullptr
};

static constexpr nfx::RelativeLiteral generateRefs[] = {
    {2216, 176},
    {2220, 218},
    {2228, 418},
    {2232, 478},
    {2236, 502},
    {2240, 774},
    {2244, 998},
    {2248, 1134},
    {2252, 1198},
    {2256, 1258},
    {2260, 2078},
    {2264, 2136},
};
static constexpr nfx::LocalBlock generateBlock = {
    "_ZZN7HasNullI10GDriveUserE4nullEvE7nullObj",
    "_ZN22KoboPlusReadingSession11_attributesE",
    8, 336, 0, generateRefs, count(generateRefs)
};
static constexpr CodeReference generateCalls[] = {
    {222, "_ZNK12QHashPrivate4DataINS_4NodeISt4pairI6Device6VolumeE15QHashDummyValueEEE8findNodeERKS5_"},
    {266, "_ZN6VolumeD1Ev"},
    {272, "_ZN6DeviceD1Ev"},
    {488, "_ZN12QHashPrivate4DataINS_4NodeISt4pairI6Device6VolumeE15QHashDummyValueEEE8detachedEPS8_"},
    {512, "_ZN12QHashPrivate4DataINS_4NodeISt4pairI6Device6VolumeE15QHashDummyValueEEE12findOrInsertERKS5_"},
    {636, "_ZN6VolumeD1Ev"},
    {642, "_ZN6DeviceD1Ev"},
    {658, "_ZdaPv"},
    {694, "_ZdaPvj"},
    {702, "_ZdlPvj"},
    {730, "_ZN12QHashPrivate4DataINS_4NodeISt4pairI6Device6VolumeE15QHashDummyValueEEE12findOrInsertERKS5_"},
    {750, "_ZN6VolumeD1Ev"},
    {756, "_ZN6DeviceD1Ev"},
    {796, "_ZN6VolumeD1Ev"},
    {802, "_ZN6DeviceD1Ev"},
    {870, "_ZNK7Content10getImageIdEv"},
    {876, "_ZNK7Content10isExternalEv"},
    {890, "_ZN5ImageC1ERK6DeviceRK7QStringS5_b"},
    {934, "_ZN5Image25generateOneThumbnailImageERK6QImageRKS_b"},
    {944, "_ZN5ImageD1Ev"},
    {1148, "_ZNK12QHashPrivate4DataINS_4NodeISt4pairI6Device6VolumeE15QHashDummyValueEEE10findBucketERKS5_"},
    {1186, "_ZN12QHashPrivate4DataINS_4NodeISt4pairI6Device6VolumeE15QHashDummyValueEEE8detachedEPS8_"},
    {1230, "_ZN12QHashPrivate4DataINS_4NodeISt4pairI6Device6VolumeE15QHashDummyValueEEE5eraseENS8_6BucketE"},
    {1236, "_ZN6VolumeD1Ev"},
    {1242, "_ZN6DeviceD1Ev"},
    {1278, "_ZN11QBasicMutex14unlockInternalEv"},
    {1316, "_ZN10QArrayData10deallocateEPS_ii"},
    {1322, "_ZN12QHashPrivate4DataINS_4NodeISt4pairI6Device6VolumeE15QHashDummyValueEEE12findOrInsertERKS5_"},
    {1590, "_ZN10QArrayData10deallocateEPS_ii"},
    {1604, "_ZN10QArrayData10deallocateEPS_ii"},
    {1612, "_ZN11QBasicMutex14unlockInternalEv"},
    {1618, "_ZN6VolumeD1Ev"},
    {1624, "_ZN6DeviceD1Ev"},
    {2014, "__stack_chk_fail"},
    {2018, "_ZN11QBasicMutex12lockInternalEv"},
    {2024, "_ZN11QBasicMutex12lockInternalEv"},
    {2030, "_ZN11QBasicMutex14unlockInternalEv"},
    {2036, "_ZN6VolumeD1Ev"},
    {2042, "_ZN6DeviceD1Ev"},
    {2050, "_ZN5QHashISt4pairI6Device6VolumeE15QHashDummyValueED1Ev"},
    {2056, "_ZN6VolumeD1Ev"},
    {2062, "_ZN6DeviceD1Ev"},
    {2098, "_ZN6VolumeD1Ev"},
    {2104, "_ZN6DeviceD1Ev"},
    {2108, "__cxa_end_cleanup"},
    {2114, "_ZN6VolumeD1Ev"},
    {2120, "_ZN6DeviceD1Ev"},
    {2154, "_ZN11QBasicMutex14unlockInternalEv"},
    {2162, "_ZN17QArrayDataPointerIDsED1Ev"},
    {2168, "_ZN17QArrayDataPointerI7QStringED1Ev"},
    {2172, "__cxa_end_cleanup"},
    {2178, "_ZN5ImageD1Ev"},
    {2186, "_ZN11QBasicMutex14unlockInternalEv"},
};
static constexpr CodeReference generateData[] = {
    {2200, "__stack_chk_guard"},
    {2204, "_ZTV6Device"},
    {2208, "__libc_single_threaded"},
    {2212, "_ZTV6Volume"},
};
static constexpr LiteralTarget generateTargets[] = {
    {2196, 30, Kind::Got},
    {2224, 288, Kind::Got},
};
static constexpr CoverSignature generate = {
    "_ZN5Image23generateThumbnailImagesERK6QImageRK6DeviceRK6VolumeRK5QListI7QStringE",
    {2268, 2192, 26, "eb42f6632beb56b32a9fd2db99df5d87e808cdcf3b2ebe9d546bcbd4b70994c4",
     generateCalls, count(generateCalls), generateData, count(generateData),
     generateTargets, count(generateTargets)},
    &generateBlock, nullptr
};

// The internal-storage call to generateThumbnailImages returns at 338.
// Calls for external storage and other users of the writer stay native.
static constexpr size_t workerSiteOffset = 0;
static constexpr size_t workerReturnOffset = 338;
static constexpr CodeReference workerSiteCalls[] = {
    {34, "_ZNK6QImage6isNullEv"},
    {58, "stat"},
    {68, "stat"},
    {78, "stat"},
    {126, "_ZNK7QString7indexOfE13QLatin1StringiN2Qt15CaseSensitivityE"},
    {168, "_ZN10QArrayData10deallocateEPS_ii"},
    {208, "_ZN10QArrayData10deallocateEPS_ii"},
    {234, "_ZN6Device16getCurrentDeviceEv"},
    {248, "_ZN5Image15generateSdImageERK6QImageRK7QStringRK6Device"},
    {256, "_ZN6QImageC1ERKS_"},
    {266, "_ZN21AsyncCoverImageWorker22coverForSdVolumeParsedERK6Volume6QImage"},
    {272, "_ZN6QImageD1Ev"},
    {278, "_ZN21AsyncCoverImageWorker4doneEv"},
    {284, "_ZN6QImageD1Ev"},
    {334, "_ZN5Image23generateThumbnailImagesERK6QImageRK6DeviceRK6Volume"},
    {342, "_ZN21AsyncCoverImageWorker20coverForVolumeParsedERK6Volume"},
    {348, "_ZN21AsyncCoverImageWorker4doneEv"},
    {354, "_Z9syncTracev"},
    {392, "_ZN21AsyncCoverImageWorker4doneEv", nfx::Branch::Tail},
    {396, "_Z9syncTracev"},
    {426, "_ZNK14QMessageLogger7warningEv"},
    {436, "_ZN6QDebuglsEPKc"},
    {444, "_ZN6QDebuglsEPKc"},
    {450, "_ZN6QDebugD1Ev"},
    {456, "_Z9syncTracev"},
    {486, "_ZNK14QMessageLogger7warningEv"},
    {496, "_ZN6QDebuglsEPKc"},
    {504, "_ZN6QDebuglsEPKc"},
    {510, "__stack_chk_fail"},
    {538, "_ZNK14QMessageLogger7warningEv"},
    {548, "_ZN6QDebuglsEPKc"},
    {556, "_ZN6QDebuglsEPKc"},
    {600, "_ZN6QDebug9putStringEPK5QCharj"},
    {614, "_ZN11QTextStreamlsEc"},
    {620, "_ZN17QArrayDataPointerIDsED1Ev"},
    {626, "_ZN17QArrayDataPointerIDsED1Ev"},
    {632, "_ZN6QDebugD1Ev"},
    {640, "_ZN17QArrayDataPointerIDsED1Ev"},
    {646, "_ZN17QArrayDataPointerIDsED1Ev"},
    {650, "__cxa_end_cleanup"},
    {664, "_ZN6QImageD1Ev"},
    {670, "_ZN6QImageD1Ev"},
    {674, "__cxa_end_cleanup"},
    {682, "_ZN6QDebugD1Ev"},
    {686, "__cxa_end_cleanup"},
    {694, "_ZN17QArrayDataPointerIDsED1Ev"},
    {700, "_ZN6QDebugD1Ev"},
    {704, "__cxa_end_cleanup"},
    {712, "_ZN17QArrayDataPointerIDsED1Ev"},
};
static constexpr CodeReference workerSiteData[] = {
    {724, "__stack_chk_guard"},
    {780, "_ZN7QString6_emptyE"},
};
static constexpr LiteralTarget workerSiteTargets[] = {
    {728, 28, Kind::Got},
    {732, 60, "/mnt/", 6},
    {736, 70, "/mnt/sd", 8},
    {740, 80, "/mnt/onboard", 13},
    {744, 112, "/mnt/sd", 8},
    {748, 296, Kind::Got},
    {752, 372, Kind::Got},
    {756, 438, "void AsyncCoverImageWorker::onImageParsed(const Volume&, const QImage&)", 72},
    {760, 446, "cowardly avoiding writing to unmounted /mnt/sd", 47},
    {764, 498, "void AsyncCoverImageWorker::onImageParsed(const Volume&, const QImage&)", 72},
    {768, 506, "cowardly avoiding writing to unmounted /mnt/onboard", 52},
    {772, 550, "void AsyncCoverImageWorker::onImageParsed(const Volume&, const QImage&)", 72},
    {776, 558, "image is null for volume", 25},
};
static constexpr CoverSignature workerSite = {
    "_ZN21AsyncCoverImageWorker13onImageParsedERK6VolumeRK6QImage",
    {784, 720, 24, "94cfe8329cb224b71b4cc1a286ae1d148ecd6c8b77a598ed5f8e72b956ba0362",
     workerSiteCalls, count(workerSiteCalls), workerSiteData, count(workerSiteData),
     workerSiteTargets, count(workerSiteTargets)},
    nullptr, nullptr
};

static constexpr CodeReference thumbnailsCalls[] = {
    {30, "_ZN5Image19imageTypesForDeviceERK6DeviceRK6Volume"},
    {42, "_ZN5Image23generateThumbnailImagesERK6QImageRK6DeviceRK6VolumeRK5QListI7QStringE"},
    {180, "_ZN10QArrayData10deallocateEPS_ii"},
    {194, "_ZN10QArrayData10deallocateEPS_ii"},
    {200, "__stack_chk_fail"},
    {206, "_ZN17QArrayDataPointerI7QStringED1Ev"},
    {210, "__cxa_end_cleanup"},
};
static constexpr CodeReference thumbnailsData[] = {
    {220, "__stack_chk_guard"},
};
static constexpr LiteralTarget thumbnailsTargets[] = {
    {224, 86, Kind::Got},
};
static constexpr CoverSignature thumbnails = {
    "_ZN5Image23generateThumbnailImagesERK6QImageRK6DeviceRK6Volume",
    {228, 216, 20, "8172dac76abe98e01646d9b6527423c693cdc336674817c4098809a951269ed9",
     thumbnailsCalls, count(thumbnailsCalls), thumbnailsData, count(thumbnailsData),
     thumbnailsTargets, count(thumbnailsTargets)},
    nullptr, nullptr
};

static constexpr CoverSignature viewVolume = {
    "_ZNK16VolumePixmapView9getVolumeEv",
    {4, 0, 0, "90c4a8651f534f6e9e85a5c077513b000d90987edd8600bf2123887c06bfbfd0",
     nullptr, 0, nullptr, 0},
    nullptr, nullptr
};

static constexpr CodeReference purgeImagesCalls[] = {
    {12, "_ZN14QReadWriteLock12lockForWriteEv"},
    {94, "_ZdaPv"},
    {120, "_ZdaPvj"},
    {148, "_ZN14QReadWriteLock6unlockEv", nfx::Branch::Tail},
};
static constexpr CoverSignature purgeImages = {
    "_ZN10ImageCache5purgeEv",
    {152, 0, 0, "71d0ff563db29a6d354e5affe7f1fff75d36a222da1f5d5942b5b2c910cb222a",
     purgeImagesCalls, count(purgeImagesCalls), nullptr, 0},
    nullptr, nullptr
};

// The local call at byte 392 has no exported target. Keep its exact
// encoding in each parser digest. All exported references are shared.
static constexpr nfx::RelativeLiteral parseAlternateRefs[] = {
    {1460, 126},
};
static constexpr nfx::LocalBlock parseAlternateBlock = {
    "_ZN8WordList11_attributesE",
    "_ZN12ReadingState11_attributesE",
    2920, 1256, 0, parseAlternateRefs, count(parseAlternateRefs)
};
static constexpr CodeReference parseAlternateCalls[] = {
    {186, "_ZeqRK7QStringS1_"},
    {198, "_ZeqRK7QStringS1_"},
    {212, "_ZNK8QVariant6toListEv"},
    {314, "_ZN17QArrayDataPointerIDsED1Ev"},
    {320, "_ZSt18_Rb_tree_incrementPKSt18_Rb_tree_node_base"},
    {338, "_ZN6Volume12setAttributeERK7QStringRK8QVariant"},
    {352, "_ZNK8QVariant8toStringEv"},
    {362, "_ZN8QVariantC1ERK7QString"},
    {370, "_ZN7Content10setImageIdERK8QVariant"},
    {376, "_ZN8QVariantD1Ev"},
    {382, "_ZN17QArrayDataPointerIDsED1Ev"},
    {400, "_ZN10ContentUrlC1Ev"},
    {406, "_ZNK6Volume17isInternetArchiveEv"},
    {428, "_ZN8QVariantC1ERK10QByteArray"},
    {436, "_ZN7Content11setMimeTypeERK8QVariant"},
    {442, "_ZN8QVariantD1Ev"},
    {462, "_ZNK10ContentUrl11downloadUrlEv"},
    {476, "_ZN8QVariantC1Eb"},
    {484, "_ZN6Volume17setHasDownloadUrlERK8QVariant"},
    {490, "_ZN8QVariantD1Ev"},
    {496, "_ZN17QArrayDataPointerIDsED1Ev"},
    {502, "_ZNK10ContentUrl8byteSizeEv"},
    {512, "_ZN8QVariantC1Ex"},
    {520, "_ZN6Volume11setEpubSizeERK8QVariant"},
    {526, "_ZN8QVariantD1Ev"},
    {532, "_ZNK10ContentUrl8epubTypeEv"},
    {540, "_ZN7Content11setEpubTypeE8EpubType"},
    {554, "_ZNK10ContentUrl11downloadUrlEv"},
    {592, "_ZN17QArrayDataPointerIDsED1Ev"},
    {600, "_ZN10ContentUrlC1Ev"},
    {606, "_ZNK6Volume17isInternetArchiveEv"},
    {620, "_ZN13LibraryParser15parseAndPickUrlERK5QListI8QVariantE14ContentUrlType"},
    {754, "_ZN10ContentUrlD1Ev"},
    {762, "_ZNK10ContentUrl11downloadUrlEv"},
    {776, "_ZN8QVariantC1Eb"},
    {784, "_ZN6Volume24setHasRedirectPreviewUrlERK8QVariant"},
    {790, "_ZN8QVariantD1Ev"},
    {796, "_ZN17QArrayDataPointerIDsED1Ev"},
    {802, "_ZNK10ContentUrl8byteSizeEv"},
    {812, "_ZN8QVariantC1Ex"},
    {820, "_ZN6Volume14setPreviewSizeERK8QVariant"},
    {826, "_ZN8QVariantD1Ev"},
    {840, "_ZNK10ContentUrl11downloadUrlEv"},
    {878, "_ZN17QArrayDataPointerIDsED1Ev"},
    {884, "_ZN10ContentUrlD1Ev"},
    {890, "_ZN10ContentUrlD1Ev"},
    {896, "_ZN17QArrayDataPointerI8QVariantED1Ev"},
    {954, "_ZN8QVariantD1Ev"},
    {968, "_ZN10QArrayData10deallocateEPS_ii"},
    {992, "_ZN8QVariantD1Ev"},
    {1006, "_ZN10QArrayData10deallocateEPS_ii"},
    {1022, "_ZN8QVariantC1ERK10QByteArray"},
    {1030, "_ZN7Content11setMimeTypeERK8QVariant"},
    {1038, "_ZN8QVariantD1Ev"},
    {1048, "_ZN13LibraryParser15parseAndPickUrlERK5QListI8QVariantE14ContentUrlType"},
    {1182, "_ZN10ContentUrlD1Ev"},
    {1196, "_ZN13LibraryParser15parseAndPickUrlERK5QListI8QVariantE14ContentUrlType"},
    {1330, "_ZN10ContentUrlD1Ev"},
    {1336, "__stack_chk_fail"},
    {1342, "_ZN8QVariantD1Ev"},
    {1348, "_ZN10ContentUrlD1Ev"},
    {1354, "_ZN17QArrayDataPointerI8QVariantED1Ev"},
    {1360, "_ZN6VolumeD1Ev"},
    {1364, "__cxa_end_cleanup"},
    {1374, "_ZN8QVariantD1Ev"},
    {1380, "_ZN17QArrayDataPointerIDsED1Ev"},
    {1386, "_ZN17QArrayDataPointerIDsED1Ev"},
    {1394, "_ZN8QVariantD1Ev"},
    {1400, "_ZN17QArrayDataPointerIDsED1Ev"},
    {1406, "_ZN10ContentUrlD1Ev"},
    {1418, "_ZN8QVariantD1Ev"},
    {1424, "_ZN17QArrayDataPointerIDsED1Ev"},
    {1436, "_ZN8QVariantD1Ev"},
};
static constexpr CodeReference parseAlternateData[] = {
    {1448, "__stack_chk_guard"},
    {1456, "_ZTV6Volume"},
    {1464, "ATTRIBUTE_METADATA_COVER_IMAGE_ID"},
    {1468, "MIME_TYPE_EPUB"},
    {1476, "MIME_TYPE_KOBO_EPUB"},
};
static constexpr LiteralTarget parseAlternateTargets[] = {
    {1452, 30, Kind::Got},
    {1472, 908, Kind::Got},
};
static constexpr CoverSignature parseAlternate = {
    "_ZN13LibraryParser17parseBookMetadataEbRK6VolumeRK4QMapI7QString8QVariantEPS4_S9_",
    {1480, 1444, 20, "41168354ee3e669ba2e3a748fcb943b222e6dcd6a9f09d842fe0d68dfec9465a",
     parseAlternateCalls, count(parseAlternateCalls), parseAlternateData, count(parseAlternateData),
     parseAlternateTargets, count(parseAlternateTargets)},
    &parseAlternateBlock, nullptr
};

static constexpr nfx::LocalBlock parseBlock = {
    "_ZN8WordList11_attributesE",
    "_ZN12ReadingState11_attributesE",
    2920, 1244, 1256, parseAlternateRefs, count(parseAlternateRefs)
};
static constexpr CoverSignature parse = {
    "_ZN13LibraryParser17parseBookMetadataEbRK6VolumeRK4QMapI7QString8QVariantEPS4_S9_",
    {1480, 1444, 20, "eeaceb835e825f675968d38c15b302d831094b149487d0265ddbd61f16a6e0e2",
     parseAlternateCalls, count(parseAlternateCalls), parseAlternateData, count(parseAlternateData),
     parseAlternateTargets, count(parseAlternateTargets)},
    &parseBlock, &parseAlternate
};

// The older provider has a different LCP image lookup path. Check its
// entire body independently, including cleanup and the QImage return.
static constexpr CodeReference retrieveLegacyCalls[] = {
    {54, "_ZNK7Content10getImageIdEv"},
    {60, "_ZNK7Content10isExternalEv"},
    {78, "_ZN5ImageC1ERK6DeviceRK7QStringS5_b"},
    {122, "_ZN5Image5imageEv"},
    {128, "_ZNK6QImage6isNullEv"},
    {138, "_ZN12QPaintDeviceC2Ev"},
    {162, "_ZN6QImageD1Ev"},
    {168, "_ZN5ImageD1Ev"},
    {216, "_ZN13ImageProvider17handleBundledUserERK6DeviceRK6Volume"},
    {222, "_ZN12QPaintDeviceC2Ev"},
    {256, "_ZN6QImageD1Ev"},
    {262, "_ZN6QImageD1Ev"},
    {268, "_ZNK6QImage6isNullEv"},
    {278, "_ZN10ImageCache14sharedInstanceEv"},
    {288, "_ZN5Image11sizeForTypeERKS_"},
    {304, "_ZN10ImageCache8getImageERK5ImageRK5QSize"},
    {310, "_ZNK6QImage6isNullEv"},
    {324, "_ZNK7Content10getImageIdEv"},
    {336, "_ZNK7Content9isLcpEpubEv"},
    {382, "_ZN10QArrayData10deallocateEPS_ii"},
    {396, "_ZN13VolumeManager17getVolumeFilePathERK6Volume"},
    {408, "_ZN11CoverParser5parseERK7QString"},
    {414, "_ZN12QPaintDeviceC2Ev"},
    {440, "_ZN6QImageD1Ev"},
    {446, "_ZN6QImageD1Ev"},
    {482, "_ZNK6QImage6isNullEv"},
    {496, "_ZN5Image23generateThumbnailImagesERK6QImageRK6DeviceRK6Volume"},
    {502, "_ZN12QPaintDeviceC2Ev"},
    {524, "_ZN12QPaintDeviceC2Ev"},
    {538, "_ZN10QArrayData10deallocateEPS_ii"},
    {546, "_ZN12QPaintDeviceC2Ev"},
    {566, "_ZN6QImageD1Ev"},
    {630, "__dynamic_cast"},
    {650, "_ZN13ImageProvider12invokeMethodERK6DeviceRK6VolumeRK7QStringP16InternetProviderP7QObject"},
    {656, "_ZN6QImageC1Ev"},
    {668, "_ZN10QArrayData10deallocateEPS_ii"},
    {674, "__stack_chk_fail"},
    {680, "_ZN6QImageD1Ev"},
    {686, "_ZN5ImageD1Ev"},
    {690, "__cxa_end_cleanup"},
    {698, "_ZN17QArrayDataPointerIDsED1Ev"},
    {704, "_ZN6QImageD1Ev"},
    {712, "_ZN17QArrayDataPointerIDsED1Ev"},
    {720, "_ZN17QArrayDataPointerIDsED1Ev"},
    {724, "__cxa_end_cleanup"},
};
static constexpr CodeReference retrieveLegacyData[] = {
    {736, "__stack_chk_guard"},
    {744, "_ZTV6QImage"},
    {752, "_ZTI7QObject"},
    {756, "_ZTI13ImageReceiver"},
};
static constexpr LiteralTarget retrieveLegacyTargets[] = {
    {740, 42, Kind::Got},
    {748, 180, Kind::Got},
};
static constexpr CoverSignature retrieveLegacy = {
    "_ZN13ImageProvider13retrieveImageERK6DeviceRK6VolumeRK7QStringP16InternetProviderP13ImageReceiver",
    {760, 732, 28, "e963d2dcd8fe49e88119c0e5a9d7afa3b91c3f71ff983de9add93617fd902a12",
     retrieveLegacyCalls, count(retrieveLegacyCalls), retrieveLegacyData, count(retrieveLegacyData),
     retrieveLegacyTargets, count(retrieveLegacyTargets)},
    nullptr, nullptr
};

static constexpr CodeReference retrieveCalls[] = {
    {54, "_ZNK7Content10getImageIdEv"},
    {60, "_ZNK7Content10isExternalEv"},
    {78, "_ZN5ImageC1ERK6DeviceRK7QStringS5_b"},
    {122, "_ZN5Image5imageEv"},
    {128, "_ZNK6QImage6isNullEv"},
    {138, "_ZN12QPaintDeviceC2Ev"},
    {162, "_ZN6QImageD1Ev"},
    {168, "_ZN5ImageD1Ev"},
    {216, "_ZN13ImageProvider17handleBundledUserERK6DeviceRK6Volume"},
    {222, "_ZN12QPaintDeviceC2Ev"},
    {256, "_ZN6QImageD1Ev"},
    {262, "_ZN6QImageD1Ev"},
    {268, "_ZNK6QImage6isNullEv"},
    {278, "_ZN10ImageCache14sharedInstanceEv"},
    {288, "_ZN5Image11sizeForTypeERKS_"},
    {304, "_ZN10ImageCache8getImageERK5ImageRK5QSize"},
    {310, "_ZNK6QImage6isNullEv"},
    {322, "_ZNK7Content9isLcpEpubEv"},
    {348, "_ZNK7Content10getImageIdEv"},
    {424, "__dynamic_cast"},
    {444, "_ZN13ImageProvider12invokeMethodERK6DeviceRK6VolumeRK7QStringP16InternetProviderP7QObject"},
    {450, "_ZN6QImageC1Ev"},
    {458, "_ZN12QPaintDeviceC2Ev"},
    {472, "_ZN10QArrayData10deallocateEPS_ii"},
    {480, "_ZN12QPaintDeviceC2Ev"},
    {500, "_ZN6QImageD1Ev"},
    {514, "_ZN10QArrayData10deallocateEPS_ii"},
    {526, "_ZN13VolumeManager17getVolumeFilePathERK6Volume"},
    {538, "_ZN11CoverParser5parseERK7QString"},
    {544, "_ZN12QPaintDeviceC2Ev"},
    {570, "_ZN6QImageD1Ev"},
    {576, "_ZN6QImageD1Ev"},
    {612, "_ZNK6QImage6isNullEv"},
    {626, "_ZN5Image23generateThumbnailImagesERK6QImageRK6DeviceRK6Volume"},
    {632, "_ZN12QPaintDeviceC2Ev"},
    {654, "_ZNK7Content12isDownloadedEv"},
    {668, "_ZN10QArrayData10deallocateEPS_ii"},
    {674, "__stack_chk_fail"},
    {686, "_ZN17QArrayDataPointerIDsED1Ev"},
    {692, "_ZN6QImageD1Ev"},
    {698, "_ZN6QImageD1Ev"},
    {704, "_ZN5ImageD1Ev"},
    {708, "__cxa_end_cleanup"},
    {714, "_ZN17QArrayDataPointerIDsED1Ev"},
    {718, "__cxa_end_cleanup"},
};
static constexpr CodeReference retrieveData[] = {
    {728, "__stack_chk_guard"},
    {736, "_ZTV6QImage"},
    {744, "_ZTI7QObject"},
    {748, "_ZTI13ImageReceiver"},
};
static constexpr LiteralTarget retrieveTargets[] = {
    {732, 42, Kind::Got},
    {740, 180, Kind::Got},
};
static constexpr CoverSignature retrieve = {
    "_ZN13ImageProvider13retrieveImageERK6DeviceRK6VolumeRK7QStringP16InternetProviderP13ImageReceiver",
    {752, 724, 28, "1be841199e7987f5607e4a81521f93560ad72acb5b53c9afb833ee880a1098b6",
     retrieveCalls, count(retrieveCalls), retrieveData, count(retrieveData),
     retrieveTargets, count(retrieveTargets)},
    nullptr, &retrieveLegacy
};

// Check the guard, instance, constructor and destructor registration
// together. The same code can have different neighbours after relinking.
static constexpr nfx::RelativeLiteral cacheLegacyRefs[] = {
    {84, 10},
    {92, 26},
    {96, 54},
    {108, 76},
};
static constexpr nfx::LocalBlock cacheLegacyBlock = {
    "_ZN25SyncManagerErrorProxyBase11DiskFullErrE",
    "NULL_IMAGE_ID",
    352, 140, 0, cacheLegacyRefs, count(cacheLegacyRefs)
};
static constexpr CodeReference cacheLegacyCalls[] = {
    {30, "__cxa_guard_acquire"},
    {40, "_ZN10ImageCacheC1Ev"},
    {58, "__aeabi_atexit"},
    {64, "__cxa_guard_release"},
    {74, "__cxa_guard_abort"},
    {78, "__cxa_end_cleanup"},
};
static constexpr CodeReference cacheLegacyData[] = {
    {100, "_ZN10ImageCacheD1Ev"},
};
static constexpr LiteralTarget cacheLegacyTargets[] = {
    {104, 60, Kind::DsoHandle},
};
static constexpr CoverSignature cacheLegacy = {
    "_ZN10ImageCache14sharedInstanceEv",
    {112, 88, 18, "f55ea4f40f4b01b67883299cb8cf9fa89193b9c2433d248b34f6d72fccacd659",
     cacheLegacyCalls, count(cacheLegacyCalls), cacheLegacyData, count(cacheLegacyData),
     cacheLegacyTargets, count(cacheLegacyTargets)},
    &cacheLegacyBlock, nullptr
};

static constexpr nfx::RelativeLiteral plugLegacyRefs[] = {
    {92, 10},
    {100, 26},
    {104, 58},
    {116, 84},
};
static constexpr nfx::LocalBlock plugLegacyBlock = {
    "_ZZN7HasNullI19OverDriveHeldVolumeE4nullEvE7nullObj",
    "_ZN21PersistedCacheManager23ShallowRenderedPageData12_attributes4E",
    488, 1324, 0, plugLegacyRefs, count(plugLegacyRefs)
};
static constexpr CodeReference plugLegacyCalls[] = {
    {32, "__cxa_guard_acquire"},
    {44, "_ZN19PlugWorkflowManagerC1Ev"},
    {64, "__aeabi_atexit"},
    {72, "__cxa_guard_release"},
    {84, "__cxa_guard_abort"},
    {88, "__cxa_end_cleanup"},
};
static constexpr CodeReference plugLegacyData[] = {
    {108, "_ZN19PlugWorkflowManagerD1Ev"},
};
static constexpr LiteralTarget plugLegacyTargets[] = {
    {112, 66, Kind::DsoHandle},
};
static constexpr CoverSignature plugLegacy = {
    "_ZN19PlugWorkflowManager14sharedInstanceEv",
    {120, 96, 18, "46ff09edf0c32fe48f086cfdce8f12ac2a93bdd5462d9ab935b554021912e21d",
     plugLegacyCalls, count(plugLegacyCalls), plugLegacyData, count(plugLegacyData),
     plugLegacyTargets, count(plugLegacyTargets)},
    &plugLegacyBlock, nullptr
};

static constexpr nfx::LocalBlock imageCacheBlock = {
    "_ZN25SyncManagerErrorProxyBase11DiskFullErrE",
    "NULL_IMAGE_ID",
    376, 140, 0, cacheLegacyRefs, count(cacheLegacyRefs)
};
static constexpr CoverSignature imageCache = {
    "_ZN10ImageCache14sharedInstanceEv",
    {112, 88, 18, "f55ea4f40f4b01b67883299cb8cf9fa89193b9c2433d248b34f6d72fccacd659",
     cacheLegacyCalls, count(cacheLegacyCalls), cacheLegacyData, count(cacheLegacyData),
     cacheLegacyTargets, count(cacheLegacyTargets)},
    &imageCacheBlock, &cacheLegacy
};

static constexpr nfx::LocalBlock plugManagerBlock = {
    "_ZZN7HasNullI19OverDriveHeldVolumeE4nullEvE7nullObj",
    "_ZN21PersistedCacheManager23ShallowRenderedPageData12_attributes4E",
    608, 1504, 1496, plugLegacyRefs, count(plugLegacyRefs)
};
static constexpr CoverSignature plugManager = {
    "_ZN19PlugWorkflowManager14sharedInstanceEv",
    {120, 96, 18, "0449960d74749e618a1db0e5de945ea93f967c2feaa8cdc8637830924bb3a80d",
     plugLegacyCalls, count(plugLegacyCalls), plugLegacyData, count(plugLegacyData),
     plugLegacyTargets, count(plugLegacyTargets)},
    &plugManagerBlock, &plugLegacy
};

} // namespace coverCode

static constexpr CoverSignature coverSignatures[] = {
    coverCode::parse, coverCode::retrieve, coverCode::imageId, coverCode::userId,
    coverCode::device, coverCode::path, coverCode::bookId
};
static constexpr auto &gridWorkerSignature = coverCode::provider;
static constexpr auto &gridPathSignature = coverCode::path;
static constexpr auto &gridGeneratorSignature = coverCode::generate;
