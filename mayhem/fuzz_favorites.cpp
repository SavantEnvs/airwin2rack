// Fuzz harness: the favorites XML loader of the plugin editor.
//
// AWConsolidatedAudioProcessorEditor::unstreamFavorites (src-juce/AWConsolidatedEditor.cpp) reads
// <settings dir>/consolidatedFavorites.xml with juce::XmlDocument and copies every child's "fx"
// attribute into a set. The editor itself needs the whole JUCE GUI stack, so this harness runs the
// same statements over the same JUCE parser (juce_core, built instrumented from JUCE 8.0.18-security):
// the input bytes are the file, written to a scratch file, parsed through XmlDocument(File).
#include <juce_core/juce_core.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <unistd.h>

namespace
{
// One scratch file for the whole process, rewritten from scratch for every input.
const char *scratchPath()
{
    static std::string path;
    if (path.empty())
    {
        const char *t = getenv("TMPDIR");
        std::string tmpl = std::string(t ? t : "/tmp") + "/favoritesXXXXXX";
        int fd = mkstemp(&tmpl[0]);
        if (fd >= 0)
            close(fd);
        path = tmpl;
    }
    return path.c_str();
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    juce::File ff(scratchPath());
    FILE *f = fopen(scratchPath(), "wb");
    if (!f)
        return -1;
    fwrite(data, 1, size, f);
    fclose(f);

    std::set<std::string> favoritesList;
    // --- the body of unstreamFavorites() ---
    if (ff.exists())
    {
        auto xd = juce::XmlDocument(ff);
        auto re = xd.getDocumentElement();

        if (!re)
            return 0; // "Favorites file is corrupted"

        for (auto *e : re->getChildIterator())
        {
            auto fn = e->getStringAttribute("fx");
            favoritesList.insert(fn.toStdString());
        }
    }
    return 0;
}
