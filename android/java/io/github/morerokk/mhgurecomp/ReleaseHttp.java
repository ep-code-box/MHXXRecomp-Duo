package io.github.morerokk.mhgurecomp;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.net.URL;
import javax.net.ssl.HttpsURLConnection;
import java.nio.charset.StandardCharsets;

/** Bounded HTTPS request on the native update worker. Uses Android's normal certificate checks. */
final class ReleaseHttp {
    static String get(String address) {
        HttpsURLConnection connection = null;
        try {
            URL url = new URL(address);
            if (!url.getProtocol().equals("https") || !url.getHost().equals("api.github.com")
                    || url.getPort() != -1 || url.getUserInfo() != null
                    || !url.getPath().matches("/repos/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+/releases/latest")) return null;
            connection = (HttpsURLConnection) url.openConnection();
            connection.setConnectTimeout(5000);
            connection.setReadTimeout(5000);
            connection.setInstanceFollowRedirects(false);
            connection.setRequestProperty("Accept", "application/vnd.github+json");
            connection.setRequestProperty("User-Agent", "MHXXRecomp-Duo-update-notice");
            if (connection.getResponseCode() != 200) return null;
            try (InputStream input = connection.getInputStream(); ByteArrayOutputStream body = new ByteArrayOutputStream()) {
                byte[] buffer = new byte[8192];
                for (int n; (n = input.read(buffer)) != -1;) {
                    if (body.size() + n > 1024 * 1024) return null;
                    body.write(buffer, 0, n);
                }
                return new String(body.toByteArray(), StandardCharsets.UTF_8);
            }
        } catch (Exception ignored) { return null; }
        finally { if (connection != null) connection.disconnect(); }
    }
}
