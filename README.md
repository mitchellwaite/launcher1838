# launcher1838
An xexmenu-style file browser and launcher designed for XEX1 dashboards like 1838. The world's first XEX1 homebrew?

Literally all this does is browse files on drives mounted to the system, and will launch xex or exe format files. It's useful on 1838 because 16mb systems don't have enough room in flash for a real dashboard, formatting hard drives are annoying, and nothing that can launch XEXes from a USB is supported.

Supports Mass0/Mass1/Mass2/HDD/CDROM/Flash browsing.

## Compilation Requirements

- Visual Studio 2003 Professional
- The Xbox 360 1838.1 SDK
- Copy the contents of Source\Samples\Media\Fonts and Source\Samples\Common from the SDK to the Media\Fonts and Common directories in this repository. Under Common/ATGResource.cpp, you will need to replace the contents of the function PackedResource::Create with the version in AtgResourcePatch.cpp for the app to function correctly
