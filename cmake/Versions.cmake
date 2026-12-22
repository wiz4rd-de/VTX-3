# Pinned versions, same file and variables as in AudioPluginsTemplate.
#
# JUCE, Catch2 and pluginval are pinned by AudioPluginsCore (its cmake/CoreVersions.cmake). Moving to a
# newer core release moves them too; docs/LICENSES.md then needs the new JUCE version (AC-L4.1 checks it).

# AudioPluginsCore release tag. Use a tag, not a branch: the checkout is cached in .cache/deps/ by this
# name. v2.0.0 is the first release with JUCE 9 (v1.0.0 pins JUCE 8, which VTX-3 cannot use: SPEC R-L2).
set(TEMPLATE_CORE_REPOSITORY "https://github.com/wiz4rd-de/AudioPluginsCore.git")
set(TEMPLATE_CORE_VERSION "v2.0.0")
