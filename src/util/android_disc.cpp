#include "util/android_disc.h"

#include "util/cab_unpack.h"
#include "util/disc_image.h"

#include <filesystem>

#if defined(__ANDROID__)
#include <jni.h>
#endif

namespace hotd::android {

namespace fs = std::filesystem;

std::string importDisc(const std::string& image, const std::string& outDir)
{
    std::string path = image;
    if (const std::string cue = disc::cueFor(path); !cue.empty()) path = cue;
    const disc::Info info = disc::probe(path);
    if (!info.ok) return "não é uma imagem de CD que dê para ler: " + info.err;
    if (!info.system.empty()) return "esta imagem é de um jogo de console, não da versão de PC de 1998";
    std::string err;
    if (!disc::extract(path, outDir, nullptr, err)) return "falha ao copiar os arquivos do CD: " + err;
    if (!cab::gameCabinet(outDir).empty())
        return "este CD guarda o jogo compactado em arquivos .CAB, que o app de celular não abre";
    // the CD music (optional: without a .cue, or on a track that cannot be read, the game runs without it)
    const std::string cue = disc::cueFor(path);
    if (!cue.empty()) {
        const fs::path music = fs::path(outDir) / "Music";
        std::string musicErr;
        disc::ripAudio(cue, music.string(), musicErr);
        // as the desktop setup (game/launcher.cpp): the US disc has tracks 2 and 6 the other way round
        std::error_code ec;
        const fs::path t2 = music / "Track02.wav", t6 = music / "Track06.wav", tmp = music / "Track02.tmp";
        if (fs::exists(t2, ec) && fs::exists(t6, ec) && fs::file_size(t2, ec) > 2 * fs::file_size(t6, ec)) {
            fs::rename(t2, tmp, ec);
            fs::rename(t6, t2, ec);
            fs::rename(tmp, t6, ec);
        }
    }
    return {};
}

} // namespace hotd::android

#if defined(__ANDROID__)
extern "C" JNIEXPORT jstring JNICALL Java_com_hotdrewrithe_touch_DiscImport_extract(JNIEnv* env, jclass, jstring image,
                                                                                    jstring outDir)
{
    auto text = [env](jstring s) {
        const char* c = env->GetStringUTFChars(s, nullptr);
        std::string r = c ? c : "";
        if (c) env->ReleaseStringUTFChars(s, c);
        return r;
    };
    std::string result;
    try {
        result = hotd::android::importDisc(text(image), text(outDir));
    } catch (const std::exception& e) {
        result = e.what();
    }
    return env->NewStringUTF(result.c_str());
}
#endif
