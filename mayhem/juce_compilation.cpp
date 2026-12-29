// juce_core's Time::getCompilationDate() references these two symbols, which JUCE's CMake normally
// generates into a file of its own. Fixed values keep the build reproducible.
namespace juce
{
const char *juce_compilationDate = "Jan 01 1970";
const char *juce_compilationTime = "00:00:00";
} // namespace juce
