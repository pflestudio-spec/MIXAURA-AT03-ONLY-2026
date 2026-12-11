# Resources

Place visual assets here (e.g. `logo.png`). The current interface is drawn entirely in code
(no binary assets), which keeps the plugin small and fast to build.

To embed images later, add to CMakeLists.txt:

```cmake
juce_add_binary_data(MixAuraTuneAssets SOURCES Resources/logo.png)
target_link_libraries(MixAuraTune PRIVATE MixAuraTuneAssets)
```
