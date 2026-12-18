# Volumetrics Renderer

A C++20 and DirectX 12 forward renderer for Blender-authored scenes, focused on real-time volumetric fog and lighting on Windows.

## Implemented features

- Static GLB scene loading with textured materials, alpha cutouts, roughness maps, and normal maps.
- Directional, point, and spot lighting on surfaces, with filtered directional shadows.
- Bounded, depth-clipped volumetric fog with uniform or animated 3D noise density.
- Directional light scattering in fog and experimental additive light shafts through gaps in foliage.
- HDR rendering, exposure, Reinhard tone mapping, and sRGB output.
- Live scene controls and debug views for shadows, depth, fog density, and transmittance.

[Project guide](PROJECT_GUIDE.md) · [Build and run](PROJECT_GUIDE.md#build-and-run)
