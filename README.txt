Nova Start tile colour/icon patch

Apply:
  unzip nova_nova_tiles_patch.zip
  cd nova_tile_patch
  python3 apply_patch.py /path/to/your/nova-project

The patch updates the Start tile colour binding, keeps tile glyphs white,
shows colour app icons in the app list, gives the eight built-in apps custom
SVG icon identities, and installs those icons through CMake.

It does not modify user layout/settings data. Build and install the project
again after applying. Qt 6.4+ development packages are required to compile.
