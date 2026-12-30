# ShellShock vehicle assets

The repository now has a ten-car gameplay catalogue, a GLB importer, a validated
runtime mesh-package reader, and vehicle handling presets. The actual uploaded
source models are not committed here: they are local source assets, several do
not include redistribution licences, and the GitHub connection used for this
work can commit text/source code but cannot transfer the binary uploads into
the repository.

## Import the eight GLB cars

Copy these eight uploaded files into `assets/vehicles/source/`:

- `white-electric-car.glb`
- `cyberpunk-sports-car.glb`
- `luxury-coupe.glb`
- `jdm-tuner-sports-car.glb`
- `1960s-fastback-coupe.glb`
- `red-sports-car.glb`
- `realistic-modern-car.glb`
- `black-sports-car.glb`

Then run:

```sh
python tools/asset_pipeline/import_vehicles.py \
  --source assets/vehicles/source \
  --output assets/vehicles/converted
```

The importer writes one `vehicle.ssmesh`, one `material.json`, and the
embedded texture files for each model, plus `vehicles.json`. Generated files
stay local under `assets/vehicles/converted/` and are ignored by Git by design.
The engine reads the SSMESH package with `renderer::MeshPackage::load`; the
loaded CPU mesh can be registered with `renderer::RenderScene`.

## The two ZIP archives

- **La Ferrari 2013 concept restyled:** the archive contains a Blender file,
  not a runtime model. Export it from Blender as GLB with transforms applied
  and textures embedded, then place the GLB in the source folder. The included
  licence HTML says CC BY-SA 3.0 and requires credit to **zenox3d** plus
  ShareAlike for derivatives.
- **Bugatti Chiron 2017:** the archive contains OBJ/MTL and a README asking for
  credit to **Bob Kimani (Kimz Auto)**. It does not contain an explicit
  redistribution licence. Exporting the OBJ to GLB is a separate conversion
  step, and public distribution should wait until the model rights are
  confirmed.

The catalogue already contains both archive cars, but marks them unavailable
for normal model loading until their export/licensing requirements are met.

## Rights notes

The eight GLB uploads did not include licence files or clear author/permission
metadata. They are supported as local project assets, but keep them out of
public builds or public asset releases until you confirm their usage rights.
See [ASSET_CREDITS.md](ASSET_CREDITS.md) for the recorded source notices.
