/*
 * RC regression gate: the settings UI must expose the same native control
 * object-names as upstream OBS master.
 *
 * These are the object names referenced by the native settings code paths
 * (LoadServices, LoadStream1Settings, SaveStream1Settings, LoadVideoSettings,
 * SaveVideoSettings, ResetEncoders). If any of them disappears from the
 * generated ui, the native save/load pipeline breaks silently.
 *
 * Source of truth: frontend/forms/OBSBasicSettings.ui (the .ui file's
 * `name=` attributes for each control). This test verifies the names are
 * present in the ui file. It does NOT require a display.
 *
 * The full runtime assertion (QMetaObject::findChild for each name) is
 * covered by the desktop verification step (xdotool + AT-SPI) in Phase 5.
 */

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

// The .ui file path is passed via the OBS_PRO_UI_FILE environment variable
// (set by CTest) or as the first command-line argument.
#include <cstdlib>

static int failures = 0;

static void expect_name(const std::string &fileContents, const char *name)
{
    // The .ui file declares each control as:
    //   <widget class="QComboBox" name="service">
    // or (for layouts, etc.):
    //   <layout class="QVBoxLayout" name="topStreamLayout">
    // A robust match: find `name="service"` (with the quotes and equals sign).
    const std::string needle = std::string("name=\"") + name + "\"";
    if (fileContents.find(needle) == std::string::npos) {
        std::fprintf(stderr, "MISSING native control object-name: %s\n", name);
        failures++;
    }
}

int main(int argc, char **argv)
{
    // The .ui file path is passed via OBS_PRO_UI_FILE (set by CTest) or argv[1].
    const char *path_env = std::getenv("OBS_PRO_UI_FILE");
    std::string path;
    if (path_env && *path_env) {
        path = path_env;
    } else if (argc >= 2) {
        path = argv[1];
    } else {
        std::fprintf(stderr, "usage: %s <path-to-OBSBasicSettings.ui>\n", argv[0]);
        return 1;
    }

    std::ifstream file(path);
    if (!file.is_open()) {
        std::fprintf(stderr, "cannot open %s\n", path.c_str());
        return 1;
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();
    const std::string contents = buffer.str();

    // --- Stream page controls (LoadServices / LoadStream1Settings /
    //     SaveStream1Settings) -------------------------------------------
    // service: the native platform selector combo (LoadServices populates it)
    expect_name(contents, "service");
    // server: the server list combo for common RTMP services
    expect_name(contents, "server");
    // customServer: the custom server URL field (rtmp_custom)
    expect_name(contents, "customServer");
    // key: the stream key / bearer token field
    expect_name(contents, "key");
    // streamKeyWidget: the frame around the stream key field
    expect_name(contents, "streamKeyWidget");
    // useAuth: the checkbox to enable username/password auth
    expect_name(contents, "useAuth");
    // authUsername / authPw: the auth credentials fields
    expect_name(contents, "authUsername");
    expect_name(contents, "authPw");
    // serverStackedWidget: the stack that switches between server list and
    //   custom server input
    expect_name(contents, "serverStackedWidget");
    // serviceCustomServer: the custom server field for rtmp_common services
    expect_name(contents, "serviceCustomServer");

    // --- Output page controls (outputMode / advOut*Encoder) ------------
    // outputMode: the simple/advanced output mode switch
    expect_name(contents, "outputMode");
    // advOutEncoder: the advanced streaming video encoder combo (ResetEncoders)
    expect_name(contents, "advOutEncoder");
    // advOutAEncoder: the advanced streaming audio encoder combo
    expect_name(contents, "advOutAEncoder");
    // advOutRecEncoder: the advanced recording video encoder combo
    expect_name(contents, "advOutRecEncoder");
    // advOutRecAEncoder: the advanced recording audio encoder combo
    expect_name(contents, "advOutRecAEncoder");

    // --- Video page controls (LoadVideoSettings / SaveVideoSettings) ---
    // baseResolution: the base resolution combo
    expect_name(contents, "baseResolution");
    // outputResolution: the output (scaled) resolution combo
    expect_name(contents, "outputResolution");
    // downscaleFilter: the downscale filter combo
    expect_name(contents, "downscaleFilter");
    // fpsType: the FPS type selector (common/integer/fraction)
    expect_name(contents, "fpsType");
    // fpsTypes: the stacked widget for the three FPS sub-widgets
    expect_name(contents, "fpsTypes");
    // fpsCommon: the common FPS combo (24, 25, 29.97, 30, etc.)
    expect_name(contents, "fpsCommon");
    // fpsInteger: the integer FPS spin box
    expect_name(contents, "fpsInteger");
    // fpsNumerator / fpsDenominator: the fractional FPS spin boxes
    expect_name(contents, "fpsNumerator");
    expect_name(contents, "fpsDenominator");

    if (failures) {
        std::fprintf(stderr, "FAIL: %d native control object-name(s) missing from OBSBasicSettings.ui\n", failures);
        return 1;
    }

    std::printf("PASS: all native control object-names present in OBSBasicSettings.ui\n");
    return 0;
}
