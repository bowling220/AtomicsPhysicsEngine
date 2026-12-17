import unreal
for n in ('dead_tree_trunk_02_diff_2k','tree_stump_01_diff_2k','fir_tree_01_trunk_a_diff_2k','fir_tree_01_trunk_b_diff_2k'):
    a = unreal.EditorAssetLibrary.load_asset('/Game/Forest/Textures/Trees/'+n)
    t = unreal.AssetExportTask(); t.object = a; t.filename = 'F:/GrokExport/out/'+n+'.png'; t.automated = True; t.prompt = False; t.replace_identical = True; t.exporter = unreal.TextureExporterPNG(); unreal.Exporter.run_asset_export_task(t)
