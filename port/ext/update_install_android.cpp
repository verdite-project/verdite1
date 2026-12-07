// Updating the APK in place (update_install.h, docs/PACKAGING.md "Updating on Android"): the release's APK is checked
// as the desktop launcher checks its file (verdite/release_update.h: SHA256SUMS signed by the release key, the
// download's SHA-256), then handed to Android's installer (VerditeActivity.java), which asks the player and replaces
// the app. Android itself also refuses an APK signed with another key or with a lower version.
#include "update_install.h"

#include <kf/platform/patch_archive.h>

#include <verdite/release_update.h>
#include <verdite/sha256.h>

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_system.h>
#include <jni.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace kf::ext {
namespace {
constexpr const char *repository = "Voicedrew11/verdite1";
constexpr const char *apk_suffix = "-android-arm64.apk";
constexpr std::int64_t apk_most_bytes = std::int64_t{256} * 1024 * 1024; // the APK is ~20 MB

// Shared with the update's thread, which may outlive the game's exit.
struct Run {
    std::mutex lock;
    UpdateInstallView view;

    void set(UpdateInstallView next) {
        std::lock_guard guard(lock);
        view = std::move(next);
    }
    void stage(std::string what) { set({UpdateInstallView::State::working, std::move(what), {}}); }
    void fail(std::string why) { set({UpdateInstallView::State::failed, {}, std::move(why)}); }
};
const std::shared_ptr<Run> run = std::make_shared<Run>();

// A JNI local reference, dropped here: the update's thread is attached for as long as SDL keeps it.
struct LocalRef {
    JNIEnv *env;
    jobject object;
    LocalRef(JNIEnv *env_, jobject object_) : env(env_), object(object_) {}
    LocalRef(const LocalRef &) = delete;
    LocalRef &operator=(const LocalRef &) = delete;
    ~LocalRef() {
        if (env && object)
            env->DeleteLocalRef(object);
    }
};

// The activity's method `name`, called on this thread; each returns "" when it worked, else why.
class Activity {
public:
    Activity()
        : env_(static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv())),
          activity_(env_, static_cast<jobject>(SDL_GetAndroidActivity())),
          type_(env_, env_ && activity_.object ? env_->GetObjectClass(activity_.object) : nullptr) {}

    [[nodiscard]] bool ready() const { return env_ && activity_.object && type_.object; }

    [[nodiscard]] bool can_install_packages() {
        jmethodID method = method_id("canInstallPackages", "()Z");
        if (!method)
            return false;
        const jboolean can = env_->CallBooleanMethod(activity_.object, method);
        return !cleared_exception() && can == JNI_TRUE;
    }

    void ask_to_install_packages() {
        if (jmethodID method = method_id("askToInstallPackages", "()V")) {
            env_->CallVoidMethod(activity_.object, method);
            (void)cleared_exception();
        }
    }

    [[nodiscard]] std::string download_to_file(const std::string &url, const std::filesystem::path &file) {
        jmethodID method = method_id("downloadToFile", "(Ljava/lang/String;Ljava/lang/String;J)Ljava/lang/String;");
        const LocalRef address(env_, method ? env_->NewStringUTF(url.c_str()) : nullptr);
        const LocalRef path(env_, address.object ? env_->NewStringUTF(file.c_str()) : nullptr);
        if (!path.object)
            return failed_call();
        const LocalRef why(env_, env_->CallObjectMethod(activity_.object, method, address.object, path.object,
                                                        static_cast<jlong>(apk_most_bytes)));
        return text_of(why);
    }

    [[nodiscard]] std::string install_package(const std::filesystem::path &file) {
        jmethodID method = method_id("installPackage", "(Ljava/lang/String;)Ljava/lang/String;");
        const LocalRef path(env_, method ? env_->NewStringUTF(file.c_str()) : nullptr);
        if (!path.object)
            return failed_call();
        const LocalRef why(env_, env_->CallObjectMethod(activity_.object, method, path.object));
        return text_of(why);
    }

private:
    jmethodID method_id(const char *name, const char *signature) {
        jmethodID method = env_->GetMethodID(static_cast<jclass>(type_.object), name, signature);
        if (!method)
            env_->ExceptionClear();
        return method;
    }

    bool cleared_exception() {
        if (!env_->ExceptionCheck())
            return false;
        env_->ExceptionClear();
        return true;
    }

    std::string failed_call() {
        env_->ExceptionClear();
        return "The app could not start the download.";
    }

    // The Java method's answer: "" or why; an exception or no answer is a failure.
    std::string text_of(const LocalRef &answer) {
        if (cleared_exception() || !answer.object)
            return "The app's installer stopped unexpectedly.";
        const char *chars = env_->GetStringUTFChars(static_cast<jstring>(answer.object), nullptr);
        if (!chars)
            return "The app's installer stopped unexpectedly.";
        std::string text(chars);
        env_->ReleaseStringUTFChars(static_cast<jstring>(answer.object), chars);
        return text;
    }

    JNIEnv *env_;
    LocalRef activity_;
    LocalRef type_;
};

// GitHub's release, or a test's (VERDITE1_UPDATE_URL with VERDITE1_UPDATE_KEY; https only, as Android allows).
verdite::ReleaseSource release_source(const std::string &tag) {
    const char *test_url = SDL_getenv("VERDITE1_UPDATE_URL");
    if (test_url && *test_url) {
        const char *test_key = SDL_getenv("VERDITE1_UPDATE_KEY");
        return {test_url, "https://", verdite::release_key_from_hex(test_key ? test_key : "").value_or(verdite::ReleaseKey{})};
    }
    // (a key that does not read is all zeros: nothing is installed)
    return {"https://api.github.com/repos/" + std::string(repository) + "/releases/tags/" + tag, "https://github.com/",
            verdite::release_key_from_hex(VERDITE1_RELEASE_KEY_HEX).value_or(verdite::ReleaseKey{})};
}

std::optional<std::string> fetch_small(const std::string &url, std::uint64_t most_bytes) {
    std::string error;
    const auto bytes = patch_archive_download(url.c_str(), &error);
    if (!bytes || bytes->size() > most_bytes)
        return std::nullopt;
    return std::string(bytes->begin(), bytes->end());
}

std::filesystem::path apk_path() {
    const char *cache = SDL_GetAndroidCachePath();
    return cache ? std::filesystem::path(cache) / "update.apk" : std::filesystem::path();
}

// On the update's own thread.
void install(Run &run, const std::string &tag) {
    Activity activity;
    const std::filesystem::path apk = apk_path();
    if (!activity.ready() || apk.empty()) {
        run.fail("The app cannot reach Android's installer.");
        return;
    }
    if (!activity.can_install_packages()) {
        activity.ask_to_install_packages();
        run.fail("Android asks first: turn on \"Allow from this source\" for Verdite1, then come back and choose Try again.");
        return;
    }
    run.stage("Checking the release " + tag);
    const verdite::TrustedAssetOrWhy release = verdite::release_trusted_asset(release_source(tag), tag, apk_suffix, fetch_small);
    if (!release.trusted) {
        run.fail(release.why);
        return;
    }
    const verdite::TrustedAsset &checked = *release.trusted;
    run.stage("Downloading " + checked.asset.name);
    if (std::string why = activity.download_to_file(checked.asset.url, apk); !why.empty()) {
        run.fail("The download stopped: " + why);
        return;
    }
    run.stage("Checking the download");
    if (verdite::file_sha256(apk).value_or("") != checked.sha256) {
        std::error_code ignored;
        std::filesystem::remove(apk, ignored);
        run.fail("The download is not the release's file (its checksum differs). Nothing was changed.");
        return;
    }
    if (std::string why = activity.install_package(apk); !why.empty()) {
        run.fail(why);
        return;
    }
    std::printf("[update] %s handed to Android's installer\n", tag.c_str());
    run.set({});
}
} // namespace

bool update_install_offered() { return KF_RELEASE != 0 || SDL_getenv("VERDITE1_UPDATE_URL") != nullptr; }

void update_install_start(const std::string &tag) {
    if (update_install_view().state == UpdateInstallView::State::working || !verdite::release_tag_is_plain(tag))
        return;
    run->stage("Starting");
    std::thread([keep = run, tag] { install(*keep, tag); }).detach();
}

UpdateInstallView update_install_view() {
    std::lock_guard guard(run->lock);
    return run->view;
}

} // namespace kf::ext
