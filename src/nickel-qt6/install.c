#include <resources.h>
#include "embedded_resources.h"
const struct nh_resources nh_resources = {
    .config_dir = NTF_CONFIG_DIR,
    .uninstall_file = NTF_CONFIG_DIR "/uninstall-now",
    .files = nh_embedded_resources,
};
