// Android phone: the PC game given as a CD image (.cue / .bin, .iso): its files and CD music copied out, with the
// desktop setup's own reader (util/disc_image.h). Called by SetupActivity (DiscImport.java).
#pragma once

#include <string>

namespace hotd::android {

// the image's files into outDir, its audio tracks into outDir/Music; "" on success, else why not (shown to the player)
std::string importDisc(const std::string& image, const std::string& outDir);

} // namespace hotd::android
