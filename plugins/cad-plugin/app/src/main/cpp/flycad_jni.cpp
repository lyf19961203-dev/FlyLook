#include <jni.h>
#include <cstdio>
#include <cstring>

extern "C" {
#include "config.h"
#include "dwg.h"
#include "common.h"
#include "bits.h"
#include "out_dxf.h"
}

extern "C" JNIEXPORT jint JNICALL
Java_dev_flylook_cadplugin_ConvertDwgActivity_nativeConvertDwgToDxf(
    JNIEnv *env,
    jobject /* thiz */,
    jstring jInPath,
    jstring jOutPath
) {
    if (!jInPath || !jOutPath) return -1;
    const char *inPath = env->GetStringUTFChars(jInPath, nullptr);
    const char *outPath = env->GetStringUTFChars(jOutPath, nullptr);
    if (!inPath || !outPath) {
        if (inPath) env->ReleaseStringUTFChars(jInPath, inPath);
        if (outPath) env->ReleaseStringUTFChars(jOutPath, outPath);
        return -2;
    }

    Dwg_Data dwg;
    std::memset(&dwg, 0, sizeof(dwg));
    int rc = dwg_read_file(inPath, &dwg);
    if (rc == 0 || rc < DWG_ERR_CRITICAL) {
        Bit_Chain dat = {};
        dat.version = dwg.header.version;
        dat.from_version = dwg.header.from_version;
        dat.fh = std::fopen(outPath, "wb");
        if (dat.fh) {
            int wrc = dwg_write_dxf(&dat, &dwg);
            std::fclose(dat.fh);
            rc = (wrc == 0 || wrc < DWG_ERR_CRITICAL) ? 0 : wrc;
        } else {
            rc = -3;
        }
    }
    dwg_free(&dwg);

    env->ReleaseStringUTFChars(jInPath, inPath);
    env->ReleaseStringUTFChars(jOutPath, outPath);
    return rc;
}
