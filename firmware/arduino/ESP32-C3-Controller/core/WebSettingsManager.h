#ifndef ESP32_C3_CONTROLLER_WEB_SETTINGS_MANAGER_H
#define ESP32_C3_CONTROLLER_WEB_SETTINGS_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>

#include "../config/Config.h"

class ControllerWebSettings {
public:

    bool begin() {
        if (initialized) return true;

        if (!preferences.begin(WEB_SETTINGS_NAMESPACE, false)) {
            Serial.println("[WebSettings] NVS initialization failed.");
            return false;
        }

        initialized = true;

        cssUrl = preferences.getString(
            "css_url",
            DASHBOARD_DEFAULT_CSS_URL
        );

        jsUrl = preferences.getString(
            "js_url",
            DASHBOARD_DEFAULT_JS_URL
        );

        // Restore defaults if stored URLs are invalid.

        if (!isValidUrl(cssUrl)) {
            cssUrl = DASHBOARD_DEFAULT_CSS_URL;
            preferences.putString("css_url", cssUrl);
        }

        if (!isValidUrl(jsUrl)) {
            jsUrl = DASHBOARD_DEFAULT_JS_URL;
            preferences.putString("js_url", jsUrl);
        }

        Serial.println("[WebSettings] Initialized.");

        return true;
    }

    const String& getCssUrl() const {
        return cssUrl;
    }

    const String& getJsUrl() const {
        return jsUrl;
    }

    bool isReady() const {
        return initialized;
    }

    bool isValidConfiguration(
        const String& newCssUrl,
        const String& newJsUrl
    ) const {
        return isValidUrl(newCssUrl) && isValidUrl(newJsUrl);
    }

    bool save(const String& newCssUrl, const String& newJsUrl) {
        if (!initialized) return false;

        if (!isValidUrl(newCssUrl) || !isValidUrl(newJsUrl)) {
            Serial.println("[WebSettings] Invalid URL.");
            return false;
        }

        const bool cssChanged = newCssUrl != cssUrl;
        const bool jsChanged = newJsUrl != jsUrl;

        // Avoid unnecessary NVS writes.

        if (!cssChanged && !jsChanged) {
            return true;
        }

        if (cssChanged) {
            if (preferences.putString("css_url", newCssUrl) == 0) {
                Serial.println("[WebSettings] CSS save failed.");
                return false;
            }

            cssUrl = newCssUrl;
        }

        if (jsChanged) {
            if (preferences.putString("js_url", newJsUrl) == 0) {
                Serial.println("[WebSettings] JS save failed.");
                return false;
            }

            jsUrl = newJsUrl;
        }

        Serial.println("[WebSettings] Settings saved.");

        return true;
    }

private:

    Preferences preferences;

    String cssUrl;
    String jsUrl;

    bool initialized = false;

    bool isValidUrl(const String& url) const {
        if (url.length() == 0 ||
            url.length() > DASHBOARD_MAX_URL_LENGTH) {
            return false;
        }

        const bool http = url.startsWith("http://");
        const bool https = url.startsWith("https://");

        if (!http && !https) {
            return false;
        }

        const size_t schemeLength = https ? 8 : 7;

        // URL must contain a hostname.

        const int hostEnd = url.indexOf('/', schemeLength);
        const int queryStart = url.indexOf('?', schemeLength);
        const int fragmentStart = url.indexOf('#', schemeLength);

        int end = url.length();

        if (hostEnd >= 0 && hostEnd < end) {
            end = hostEnd;
        }

        if (queryStart >= 0 && queryStart < end) {
            end = queryStart;
        }

        if (fragmentStart >= 0 && fragmentStart < end) {
            end = fragmentStart;
        }

        if (end <= static_cast<int>(schemeLength)) {
            return false;
        }

        // Reject whitespace and unsafe HTML characters.

        for (size_t i = 0; i < url.length(); i++) {
            const uint8_t c = static_cast<uint8_t>(url.charAt(i));

            if (c <= 0x20 || c == 0x7F ||
                c == '"' || c == '\'' ||
                c == '<' || c == '>') {
                return false;
            }
        }

        return true;
    }
};

#endif