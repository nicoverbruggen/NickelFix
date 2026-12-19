#include "retired_typefix.h"
#include <cstdio>
#include <cstdlib>
static void require(bool ok) { if (!ok) std::abort(); }
int main()
{
    char folder[] = "retired-typefix-XXXXXX";
    require(mkdtemp(folder));
    require(chdir(folder) == 0);
    require(nfx::removeRetiredTypefixMarker("missing"));
    FILE *f = fopen("empty", "w"); require(f); fclose(f);
    require(nfx::removeRetiredTypefixMarker("empty"));
    require(access("empty", F_OK) != 0);
    f = fopen("existing", "w"); require(f); fputs("plugin", f); fclose(f);
    require(!nfx::removeRetiredTypefixMarker("existing"));
    require(access("existing", F_OK) == 0);
    require(symlink("existing", "link") == 0);
    require(!nfx::removeRetiredTypefixMarker("link"));
    require(mkdir("directory", 0700) == 0);
    require(!nfx::removeRetiredTypefixMarker("directory"));
    require(unlink("link") == 0); require(unlink("existing") == 0); require(rmdir("directory") == 0);
    require(chdir("..") == 0); require(rmdir(folder) == 0);
}
