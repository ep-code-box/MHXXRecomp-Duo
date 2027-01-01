package io.github.morerokk.mhgurecomp;
import java.net.*;
import java.io.*;
import java.security.cert.Certificate;
import javax.net.ssl.HttpsURLConnection;

public class ReleaseHttpTest {
    static int code=200, connections;
    static byte[] content="{\"tag_name\":\"0.11.3-duo.170\"}".getBytes();
    static boolean fail, disconnected;
    static class Fake extends HttpsURLConnection {
        Fake(URL u) { super(u); connections++; }
        public String getCipherSuite() { return "test"; }
        public Certificate[] getLocalCertificates() { return null; }
        public Certificate[] getServerCertificates() { return null; }
        public void connect() {}
        public void disconnect() { disconnected=true; }
        public boolean usingProxy() { return false; }
        public int getResponseCode() throws IOException {
            assert getConnectTimeout()==5000 && getReadTimeout()==5000;
            assert !getInstanceFollowRedirects();
            assert "application/vnd.github+json".equals(getRequestProperty("Accept"));
            if(fail) throw new SocketTimeoutException();
            return code;
        }
        public InputStream getInputStream() { return new ByteArrayInputStream(content); }
    }
    public static void main(String[] args) {
        URL.setURLStreamHandlerFactory(p -> "https".equals(p) ? new URLStreamHandler() {
            protected URLConnection openConnection(URL u) { return new Fake(u); }
        } : null);
        String good="https://api.github.com/repos/ep-code-box/MHXXRecomp-Duo/releases/latest";
        assert ReleaseHttp.get(good).contains("duo.170") && disconnected;
        for(int status : new int[]{301,403,404,500}) {code=status;assert ReleaseHttp.get(good)==null;}
        code=200;content=new byte[1024*1024+1];assert ReleaseHttp.get(good)==null;
        fail=true;assert ReleaseHttp.get(good)==null;fail=false;
        int before=connections;
        for(String bad : new String[]{"http://api.github.com/repos/a/b/releases/latest","https://evil.test/repos/a/b/releases/latest","https://api.github.com:443/repos/a/b/releases/latest","https://user@api.github.com/repos/a/b/releases/latest","https://api.github.com/repos/a/b/contents/file"}) assert ReleaseHttp.get(bad)==null;
        assert connections==before;
        System.out.println("PASS: bounded HTTPS, status failures, timeout, host/path restrictions and cleanup");
    }
}
