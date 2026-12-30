// Pipelines kept on disk: a later start uses them, and nothing that can be wrong with the file stops a program or spoils its pictures.
// Each start is this program again, with a case that draws and looks at its pixels.
#include "check.h"

#include <stdlib.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

extern const char *own_path;
static std::string folder, file;
struct Start { int result; std::string said; bool says(const char *what) const { return said.find(what) != std::string::npos; } };

static Start start(const char *before = "")
{
    const std::string command = std::string(before) + " HOME='" + folder + "' KIT_TRACE=1 PICTURES= '" + own_path + "' textured 2>&1";
    Start made = {-1, {}};
    FILE *output = popen(command.c_str(), "r");
    char part[4096];
    for (size_t got; output && (got = fread(part, 1, sizeof part, output));) made.said.append(part, got);
    if (output) made.result = pclose(output);
    if (made.result) fprintf(stderr, "%s", made.said.c_str());
    return made;
}
static std::string content(const std::string &path)
{
    std::string all;
    FILE *from = fopen(path.c_str(), "rb");
    char part[65536];
    for (size_t got; from && (got = fread(part, 1, sizeof part, from));) all.append(part, got);
    if (from) fclose(from);
    return all;
}
static void put(const std::string &path, const std::string &all)
{
    FILE *to = fopen(path.c_str(), "wb");
    CHECK(to && fwrite(all.data(), 1, all.size(), to) == all.size());
    if (to) fclose(to);
}
static bool exists(const std::string &path) { return !access(path.c_str(), F_OK); }

static void kept()
{
    char name[] = "/tmp/kit_kept.XXXXXX";
    CHECK(mkdtemp(name));
    folder = name;
    for (const char *part : {"/Library", "/Library/Application Support"}) mkdir((folder + part).c_str(), 0700);
    const std::string support = folder + "/Library/Application Support/kit-d3d12-test";
    file = support + "/pipelines-12.bin";
    const char *const used = "bytes of kept pipelines", *const anew = "made anew";

    Start first = start();
    CHECK(first.result == 0 && !first.says(used) && !first.says(anew));
    const std::string good = content(file);
    CHECK(good.size() > 1000 && !exists(file + ".new"));
    Start second = start();
    CHECK(second.result == 0 && second.says(used) && !second.says(anew));
    CHECK(content(file) == good); // nothing new, nothing written

    struct Damage { const char *what; std::string all; };
    auto changed = [&](size_t at) { std::string all = good; all[at] = char(all[at] ^ 0x5a); return all; };
    std::string huge = good, longer = good + "more";
    memset(&huge[80], 0x7f, 8);
    const Damage damages[] = {{"empty", ""}, {"a few bytes", "kit12ps1"}, {"half", good.substr(0, good.size() / 2)}, {"longer", longer}, {"other words", std::string(good.size(), 'x')},
        {"one byte in the middle", changed(good.size() / 2)}, {"the last byte", changed(good.size() - 1)}, {"an impossible size", huge}, {"another kind", changed(0)},
        {"another build of the program", changed(8)}, {"another macOS", changed(24)}, {"another MoltenVK", changed(56)}, {"another processor", changed(72)}, {"the sum", changed(90)}};
    for (const Damage &damage : damages) {
        put(file, damage.all);
        const Start after = start();
        if (after.result || after.says(used) || !after.says(anew)) fprintf(stderr, "with this file: %s\n%s", damage.what, after.said.c_str()), ++failures;
        CHECK(content(file).size() == good.size()); // and there is a good one again
        CHECK(start().says(used));
    }

    put(file + ".new", "left behind"); // by a program that was ended while it wrote
    unlink(file.c_str());
    CHECK(start().result == 0 && content(file).size() == good.size() && !exists(file + ".new"));

    // A full disk: no file may be longer than a block here.
    unlink(file.c_str());
    Start full = start("trap '' XFSZ; ulimit -f 1;");
    CHECK(full.result == 0 && full.says("could not be kept") && !exists(file) && !exists(file + ".new"));
    CHECK(start().result == 0 && exists(file));

    // Nowhere to write, or no file at its place.
    const std::string whole = content(file);
    chmod(support.c_str(), 0500);
    CHECK(start().result == 0 && content(file) == whole);
    chmod(support.c_str(), 0700);
    unlink(file.c_str()), mkdir(file.c_str(), 0700);
    CHECK(start().result == 0);
    rmdir(file.c_str());

    // The same program four times at once.
    const std::string one = "HOME='" + folder + "' PICTURES= '" + own_path + "' textured";
    CHECK(!system(("for i in 1 2 3 4; do " + one + " > /dev/null 2>&1 & p=\"$p $!\"; done; for i in $p; do wait $i || exit 1; done").c_str()));
    CHECK(start().says(used));
    CHECK(!system(("rm -r '" + folder + "'").c_str()));
}

const Case kept_cases[] = {{"kept", kept}, {nullptr, nullptr}};
