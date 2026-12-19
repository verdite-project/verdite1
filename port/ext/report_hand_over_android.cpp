// Android's hand-over (report_hand_over.h): the user folder is the app's own, which no browser can
// pick from, so the activity (VerditeActivity.java) copies the zip into Downloads/Verdite1 first.
#include "report_hand_over.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_system.h>
#include <jni.h>

#include <cstdio>

namespace kf::ext {
namespace {

// The activity's saveReportToDownloads: where the copy went ("Download/Verdite1/<name>"), or "".
std::string copy_to_downloads(const std::filesystem::path &zip) {
    auto *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (env == nullptr || activity == nullptr)
        return {};
    std::string where;
    jclass type = env->GetObjectClass(activity);
    const jmethodID method =
        env->GetMethodID(type, "saveReportToDownloads", "(Ljava/lang/String;)Ljava/lang/String;");
    const std::u8string path_text = zip.u8string();
    jstring path = env->NewStringUTF(std::string(path_text.begin(), path_text.end()).c_str());
    auto answer = static_cast<jstring>(method != nullptr && path != nullptr
                                           ? env->CallObjectMethod(activity, method, path)
                                           : nullptr);
    if (env->ExceptionCheck())
        env->ExceptionClear();
    else if (answer != nullptr) {
        if (const char *text = env->GetStringUTFChars(answer, nullptr)) {
            where = text;
            env->ReleaseStringUTFChars(answer, text);
        }
    }
    if (answer != nullptr)
        env->DeleteLocalRef(answer);
    if (path != nullptr)
        env->DeleteLocalRef(path);
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
    return where;
}

} // namespace

std::string report_hand_over(const std::filesystem::path &zip, const std::string &url) {
    const std::string where = copy_to_downloads(zip);
    if (where.empty())
        return "The report was made, but could not be copied into Downloads.";
    if (!SDL_OpenURL(url.c_str()))
        std::fprintf(stderr, "[report] the browser did not open: %s\n", SDL_GetError());
    return "Report saved in " + where + ". Attach it in the GitHub form in your browser.";
}

const char *report_hand_over_how() {
    return "opens a form on GitHub in your browser. The file goes in Downloads, Verdite1: say what "
           "happened in the "
           "form and attach the file.";
}

} // namespace kf::ext
