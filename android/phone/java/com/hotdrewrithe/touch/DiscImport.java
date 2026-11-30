package com.hotdrewrithe.touch;

/** The game's own CD image reader (src/util/android_disc.cpp, in libmain.so). */
final class DiscImport {
    private DiscImport() {
    }

    /** The image's files and CD music into outDir; an empty string on success, else what went wrong. */
    static String run(String image, String outDir) {
        System.loadLibrary("SDL3");
        System.loadLibrary("main");
        return extract(image, outDir);
    }

    private static native String extract(String image, String outDir);
}
