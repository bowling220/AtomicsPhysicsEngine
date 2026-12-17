import unreal, json, os
OUT = 'F:/GrokExport/out/'; ea = unreal.EditorAssetLibrary; info = {}; tex = set()
def run(asset, ext, exporter, opt=None):
    t = unreal.AssetExportTask(); t.object = asset; t.filename = OUT + asset.get_name() + ext; t.automated = True; t.prompt = False; t.replace_identical = True; t.exporter = exporter
    if opt: t.options = opt
    return unreal.Exporter.run_asset_export_task(t)
for d in ('/Game/Forest/TreeMeshes', '/Game/Forest/Meshes'):
    for p in ea.list_assets(d, recursive=True):
        a = ea.load_asset(p)
        if not isinstance(a, unreal.StaticMesh) or a.get_name() in ('SM_Terrain', 'SM_Plot', 'SM_Water'): continue
        o = unreal.FbxExportOption(); o.collision = False; o.level_of_detail = False
        try: o.set_editor_property('export_source_mesh', True)
        except Exception as e: unreal.log_warning('no source option %s' % e)
        ok = run(a, '.fbx', unreal.StaticMeshExporterFBX(), o); mats = []
        for m in a.static_materials:
            mi = m.material_interface; names = []
            if mi:
                try: ts = unreal.MaterialEditingLibrary.get_used_textures(mi.get_base_material()) if not isinstance(mi, unreal.MaterialInstance) else [v.parameter_value for v in mi.texture_parameter_values]
                except Exception as e: ts = []
                for t in ts:
                    if t: names.append(t.get_name()); tex.add(t)
            mats.append([str(m.material_slot_name), mi.get_name() if mi else None, names])
        info[a.get_name()] = {'ok': ok, 'tris': a.get_num_triangles(0), 'mats': mats, 'box': str(a.get_bounding_box())}
for t in tex:
    if isinstance(t, unreal.Texture2D): run(t, '.png', unreal.TextureExporterPNG())
json.dump(info, open(OUT + 'info.json', 'w'), indent=1); unreal.log('EXPORT DONE %d' % len(info))
