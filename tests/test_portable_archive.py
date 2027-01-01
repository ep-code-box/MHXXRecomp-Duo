"""Exercise the personal build's restored tar reader, extracted verbatim from ImportActivity."""
import io
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root/'android/java/io/github/morerokk/mhgurecomp/ImportActivity.java').read_text()
methods = source[source.index('    private static long octal('):source.index('    // the mods folder there')]
java = '''import java.io.*;
class ArchiveHarness {
    boolean stop;
    void show(String message) {}
'''+methods+'''
    public static void main(String[] args) throws Exception {
        String result = new ArchiveHarness().untar(new File(args[0]),new File(args[1]));
        if (result != null) throw new IOException(result);
    }
}
'''
jdk = os.environ.get('JAVA_HOME', '/Library/Java/JavaVirtualMachines/temurin-21.jdk/Contents/Home')
with tempfile.TemporaryDirectory(prefix='duo-tar-test-') as tmp:
    work = Path(tmp)
    (work/'ArchiveHarness.java').write_text(java)
    subprocess.run([jdk+'/bin/javac', '-d', tmp, str(work/'ArchiveHarness.java')],check=True)
    archive = work/'fixture.tar'
    with tarfile.open(archive,'w',format=tarfile.PAX_FORMAT) as tar:
        for name in ['data/exefs/main','data/romfs/empty','mods/한글/long-name-'+'x'*120,'save_0/system','data/../../escape']:
            content=b'fixture'; item=tarfile.TarInfo(name);item.size=len(content);tar.addfile(item,io.BytesIO(content))
        link=tarfile.TarInfo('data/link');link.type=tarfile.SYMTYPE;link.linkname='../../escape';tar.addfile(link)
    home=work/'home';home.mkdir()
    subprocess.run([jdk+'/bin/java','-cp',tmp,'ArchiveHarness',str(archive),str(home)],check=True)
    assert (home/'data/exefs/main').read_bytes()==b'fixture'
    assert (home/'mods/한글'/('long-name-'+'x'*120)).exists()
    assert not (home/'save_0').exists() and not (work/'escape').exists() and not (home/'data/link').exists()
    outside=work/'outside';outside.mkdir();other=work/'other';other.mkdir();(other/'data').symlink_to(outside,target_is_directory=True)
    result=subprocess.run([jdk+'/bin/java','-cp',tmp,'ArchiveHarness',str(archive),str(other)],capture_output=True)
    assert result.returncode and not any(outside.iterdir())
    broken=work/'broken.tar';broken.write_bytes(archive.read_bytes()[:515]);target=work/'broken-home';target.mkdir()
    result=subprocess.run([jdk+'/bin/java','-cp',tmp,'ArchiveHarness',str(broken),str(target)],capture_output=True)
    assert result.returncode
print('PASS: portable tar, PAX/long UTF-8 paths, saves excluded, traversal/symlink escape and truncated input')
