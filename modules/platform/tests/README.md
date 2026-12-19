## Visual Test
IF you want to build visual tests use:

```sh
cmake --preset debug -DBUILD_TESTING=ON

cmake --build build --target ladybyte-window-visual
```

And run it manually:

```sh
./build/mpdules/platform/tests/ladybyte-window-visual
```
