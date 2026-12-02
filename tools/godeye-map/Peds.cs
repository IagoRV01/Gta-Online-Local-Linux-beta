using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using System.Xml.Linq;
using CodeWalker.GameFiles;
using SharpDX;

// GodEye's players as they are (2026-12-02), part 2: the freemode characters' clothes, for the 3D map.
//   ped/<g>_<comp>_<drawable>.bin   one piece of clothing (g = m/f, comp 0..11, drawable = the game's own index, the one
//                                   GET_PED_DRAWABLE_VARIATION gives), posed standing with the arms down, metres, z up
//   ped/<g>_<comp>_<drawable>.tex   its texture variations (a "GET1" pack)
//   ped/p<g>_<anchor>_<drawable>.*  props (hats, glasses...), the same way
//   ped/index.json                  { m: { "<comp>": [[texture keys per variation], ...] }, f: ..., pm: props, pf: ... }
// The game numbers each component's drawables across its packs: the base ones first, then each DLC pack's
// (mp_m_freemode_01_<pack>.ymt) in the order dlclist.xml loads them.
static partial class Map3D
{
    const int TexPed = 128;

    sealed class PedPart
    {
        public string Coll = "";       // the folder its files are in: mp_m_freemode_01 or mp_m_freemode_01_<pack>
        public int Local;              // its index in that collection
        public MCPVDrawblData Data;    // null for props
        public int NumTex;
        public string PropName = "";   // props: p_head_000 etc.
        public string[] PropTex = Array.Empty<string>();
    }

    sealed class PedFiles
    {
        public Dictionary<string, RpfFileEntry> Files = new();   // "<collection>/<file name>" -> entry
        public Dictionary<string, List<RpfFileEntry>> AllCopies = new();   // every copy of each, for the choice between them
        public Dictionary<string, (int order, RpfFileEntry fe, int feOrder)> Ymts = new();   // ymt name -> the first pack that has it (its place in the
                                                                                          // numbering), the copy of the last pack that has it (patches win)
        public RpfFileEntry SkelM, SkelF;
        public List<RpfFileEntry> ShopMetas = new();   // the packs' shop_ped_apparel metas (each item's pack and local index)
    }

    static readonly string[] PropAnchorNames = { "p_head", "p_eyes", "p_ears", "p_mouth", "p_lhand", "p_rhand", "p_lwrist", "p_rwrist", "p_hip", "p_lfoot", "p_rfoot" };

    static List<string> DlcOrder(string gta)
    {
        var order = new List<string>();
        foreach (var rel in new[] { "mods/update/update.rpf", "update/update.rpf" })
        {
            if (!File.Exists(Path.Combine(gta, rel))) continue;
            var rpf = new RpfFile(Path.Combine(gta, rel), rel); rpf.ScanStructure(null, null);
            var fe = AllEntriesDeep(rpf).OfType<RpfFileEntry>().FirstOrDefault(e => e.NameLower == "dlclist.xml");
            if (fe == null) continue;
            var xml = XDocument.Parse(Encoding.UTF8.GetString(fe.File.ExtractFile(fe)).TrimStart('﻿'));
            foreach (var it in xml.Descendants("Paths").Elements("Item"))
            {
                var m = Regex.Match(it.Value.Trim().ToLowerInvariant(), @"dlcpacks[:\\/]+([^\\/]+)");
                if (m.Success && !order.Contains(m.Groups[1].Value)) order.Add(m.Groups[1].Value);
            }
            break;
        }
        return order;
    }

    static PedFiles ScanPeds(string gta)
    {
        var pf = new PedFiles();
        var dlc = DlcOrder(gta);
        Console.WriteLine($"dlclist: {dlc.Count} packs: {string.Join(" ", dlc)}");
        foreach (var rel in GameRpfs(gta))
        {
            RpfFile rpf;
            try { rpf = new RpfFile(Path.Combine(gta, rel), rel); rpf.ScanStructure(null, null); } catch { continue; }
            foreach (var e in AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry fe) continue;
                string n = fe.NameLower, path = fe.Path.ToLowerInvariant().Replace('\\', '/');
                if (n == "mp_m_freemode_01.yft") { pf.SkelM ??= fe; continue; }
                if (n.EndsWith(".meta") && n.Contains("freemode_01")) { pf.ShopMetas.Add(fe); continue; }
                if (n == "mp_f_freemode_01.yft") { pf.SkelF ??= fe; continue; }
                if (n.EndsWith(".ymt") && (n.StartsWith("mp_m_freemode_01") || n.StartsWith("mp_f_freemode_01")))
                {
                    var m = Regex.Match(path, @"dlcpacks/([^/]+)/");
                    int order = m.Success ? dlc.IndexOf(m.Groups[1].Value) : -1;
                    if (m.Success && order < 0) order = 100000;   // a pack outside dlclist (an add-on): last
                    string key = Path.GetFileNameWithoutExtension(n);
                    // its place: the first pack in dlclist that has it; its copy: the last one (patches win, update.rpf's dlc_patch over all)
                    int feOrder = path.Contains("dlc_patch/") ? 1000000 : !m.Success ? -1 : order;
                    if (pf.Ymts.TryGetValue(key, out var had))
                    {
                        int first = had.order;
                        if (m.Success && (first < 0 || first >= 100000 || order < first)) first = order;
                        if (!m.Success && !path.Contains("dlc_patch/")) first = -1;
                        pf.Ymts[key] = feOrder >= had.feOrder ? (first, fe, feOrder) : (first, had.fe, had.feOrder);
                    }
                    else pf.Ymts[key] = (m.Success ? order : path.Contains("dlc_patch/") ? 100000 : -1, fe, feOrder);
                    continue;
                }
                if (!n.EndsWith(".ydd") && !n.EndsWith(".ytd") && !n.EndsWith(".ydr")) continue;
                // the files sit in a folder named after their collection, or are named "<collection>^<file>"
                string coll, file;
                int caret = n.IndexOf('^');
                if (caret > 0) { coll = n[..caret]; file = n[(caret + 1)..]; }
                else
                {
                    var parts = path.Split('/');
                    coll = parts.Length >= 2 ? parts[^2] : ""; file = n;
                    if (coll.EndsWith(".rpf")) continue;
                }
                if (!coll.Contains("freemode_01")) continue;
                string k = coll + "/" + file;
                if (!pf.AllCopies.TryGetValue(k, out var copies)) pf.AllCopies[k] = copies = new List<RpfFileEntry>();
                copies.Add(fe);
                if (pf.Files.TryGetValue(k, out var old) && old.Path.Contains("dlc_patch") && !fe.Path.Contains("dlc_patch")) continue;
                pf.Files[k] = fe;
            }
        }
        return pf;
    }

    // a gender's ymts in load order: the base one, then the packs'
    static List<(string coll, PedFile ymt)> PedCollections(PedFiles pf, string model)
    {
        var list = pf.Ymts.Where(kv => kv.Key == model || kv.Key.StartsWith(model + "_"))
                          .OrderBy(kv => kv.Key == model ? -1 : kv.Value.order).ThenBy(kv => kv.Key).ToList();
        var outList = new List<(string, PedFile)>();
        foreach (var kv in list)
        {
            try
            {
                var p = new PedFile();
                p.Load(kv.Value.fe.File.ExtractFile(kv.Value.fe), kv.Value.fe);
                if (p.VariationInfo != null) outList.Add((kv.Key, p));
            }
            catch (Exception ex) { Console.Error.WriteLine(kv.Key + ": " + ex.Message); }
        }
        return outList;
    }

    // every component's drawables in the game's numbering
    static List<PedPart>[] ComponentParts(List<(string coll, PedFile ymt)> colls)
    {
        var comps = new List<PedPart>[12];
        for (int c = 0; c < 12; c++) comps[c] = new List<PedPart>();
        foreach (var (coll, ymt) in colls)
        {
            var vi = ymt.VariationInfo;
            for (int c = 0; c < 12; c++)
            {
                var cd = vi.GetComponentData(c);
                if (cd?.DrawblData3 == null) continue;
                for (int i = 0; i < cd.DrawblData3.Length; i++)
                {
                    var d = cd.DrawblData3[i];
                    // CodeWalker only sets the component type for components not stored first in the ymt
                    // (`compInd > 0`): a pack's first one (masks, or a hair pack's hair) would be named head_...
                    d.ComponentType = c;
                    comps[c].Add(new PedPart { Coll = coll, Local = i, Data = d, NumTex = d.TexData?.Length ?? 0 });
                }
            }
        }
        return comps;
    }

    // props per anchor in the same numbering
    static List<PedPart>[] PropParts(List<(string coll, PedFile ymt)> colls)
    {
        var anchors = new List<PedPart>[PropAnchorNames.Length];
        for (int a = 0; a < anchors.Length; a++) anchors[a] = new List<PedPart>();
        foreach (var (coll, ymt) in colls)
        {
            var pi = ymt.VariationInfo.PropInfo;
            var metas = pi?.PropMetaData;
            if (metas == null) continue;
            var count = new int[anchors.Length];
            foreach (var pm in metas)
            {
                int a = pm.Data.anchorId;
                if (a < 0 || a >= anchors.Length) continue;
                int local = pm.Data.propId;
                var tex = new List<string>();
                var td = pm.TexData;
                for (int t = 0; t < (td?.Length ?? 0); t++) tex.Add(PropAnchorNames[a] + "_diff_" + local.ToString("000") + "_" + (char)('a' + t % 26));
                anchors[a].Add(new PedPart { Coll = PropColl(coll), Local = local, NumTex = tex.Count, PropName = PropAnchorNames[a] + "_" + local.ToString("000"), PropTex = tex.ToArray() });
                count[a]++;
            }
        }
        return anchors;
    }

    static string PropColl(string coll)
    {
        foreach (var m in new[] { "mp_m_freemode_01", "mp_f_freemode_01" })
            if (coll.StartsWith(m)) return m + "_p" + coll[m.Length..];
        return coll + "_p";
    }

    // ---- the skeleton, and the pose the map shows: standing, the arms down by the sides (the files are in a T-pose)
    sealed class PedSkel
    {
        public Matrix[] Abs = Array.Empty<Matrix>();   // each bone's bind pose in the model's space
        public Matrix[] Skin = Array.Empty<Matrix>();  // bind -> posed, per bone
        public Dictionary<string, int> ByName = new();
    }

    static PedSkel LoadSkel(RpfFileEntry fe)
    {
        var yft = RpfFile.GetFile<YftFile>(fe);
        var sk = yft?.Fragment?.Drawable?.Skeleton ?? throw new Exception("no skeleton in " + fe.Name);
        var bones = sk.Bones.Items;
        var ps = new PedSkel { Abs = new Matrix[bones.Length], Skin = new Matrix[bones.Length] };
        var parent = new int[bones.Length];
        for (int i = 0; i < bones.Length; i++)
        {
            ps.Abs[i] = bones[i].AbsTransform;
            ps.Skin[i] = Matrix.Identity;
            ps.ByName[bones[i].Name ?? ""] = i;
            parent[i] = bones[i].ParentIndex;
        }
        bool Under(int b, int root) { for (int k = b, n = 0; k >= 0 && n < 64; k = parent[k], n++) if (k == root) return true; return false; }
        foreach (var side in new[] { "L", "R" })
        {
            if (!ps.ByName.TryGetValue($"SKEL_{side}_UpperArm", out int up) || !ps.ByName.TryGetValue($"SKEL_{side}_Hand", out int hand)) continue;
            Vector3 sh = ps.Abs[up].TranslationVector, hd = ps.Abs[hand].TranslationVector, d = hd - sh;
            float elev = MathF.Atan2(d.Z, MathF.Sqrt(d.X * d.X + d.Y * d.Y)), want = -78f * MathF.PI / 180f;
            Matrix best = Matrix.Identity; float bestZ = float.MaxValue;
            foreach (float sign in new[] { 1f, -1f })
            {   // about the shoulder, round the forward (y) axis: whichever way takes the hand down
                var m = Matrix.Translation(-sh) * Matrix.RotationY(sign * (elev - want)) * Matrix.Translation(sh);
                float z = Vector3.TransformCoordinate(hd, m).Z;
                if (z < bestZ) { bestZ = z; best = m; }
            }
            for (int b = 0; b < bones.Length; b++) if (Under(b, up)) ps.Skin[b] = best;
            Console.WriteLine($"  arm {side}: {elev * 180 / MathF.PI:0} deg -> -78, hand z {hd.Z:0.00} -> {bestZ:0.00}");
        }
        return ps;
    }

    static readonly Dictionary<int, string> PropBones = new() { [0] = "SKEL_Head", [1] = "SKEL_Head", [2] = "SKEL_Head", [6] = "SKEL_L_Hand", [7] = "SKEL_R_Hand" };

    // one drawable's meshes, posed: skinned vertices by their bone weights; `attach` places a prop at its bone
    static List<Mesh> PedMeshes(DrawableBase d, PedSkel skel, string varPrefix, string varKey, Dictionary<string, Texture> ownTex, int attach = -1)
    {
        var outList = new List<Mesh>();
        var models = d?.DrawableModels?.High;
        if (models == null) return outList;
        foreach (var model in models)
            foreach (var g in model.Geometries ?? Array.Empty<DrawableGeometry>())
            {
                var vd = g.VertexData; var ixs = g.IndexBuffer?.Indices;
                if (vd?.VertexBytes == null || ixs == null || vd.Info == null) continue;
                string shader = ShaderName(g.Shader);
                if (shader.Contains("shadow")) continue;
                string kind = shader.Contains("hair") ? "hair" : shader.Contains("decal") ? "decal" : shader.Contains("alpha") || shader.Contains("cutout") ? "cut" : "";
                // the texture: a variation one (<comp>_diff_<nnn>_<letter>_...) is the part's own; anything else from the drawable's dictionary
                string texKey = "";
                var pl = g.Shader?.ParametersList;
                if (pl?.Parameters != null)
                    foreach (var want in DiffuseNames)
                    {
                        for (int i = 0; i < pl.Parameters.Length && i < pl.Hashes.Length; i++)
                            if ((uint)pl.Hashes[i] == want && pl.Parameters[i].Data is TextureBase tb && tb.NameHash != 0)
                            {
                                string tn = (tb.Name ?? "").ToLowerInvariant();
                                var own = d.ShaderGroup?.TextureDictionary?.Lookup(tb.NameHash);
                                if (own?.Data != null) { texKey = ((tb.NameHash * 2654435761u) ^ 0xA5A5A5A5u).ToString("x8"); ownTex[texKey] = own; }
                                else if (varKey != "") texKey = varKey;   // the part's own variation texture
                                break;
                            }
                        if (texKey != "") break;
                    }
                ulong flags = vd.Info.Flags, types = (ulong)vd.Info.Types;
                int stride = vd.VertexStride, off = 0;
                var compOff = new int[16]; var compType = new int[16];
                for (int c = 0; c < 16; c++)
                {
                    compOff[c] = -1;
                    if (((flags >> c) & 1) == 0) continue;
                    var ct = (VertexComponentType)((types >> (c * 4)) & 0xF);
                    compOff[c] = off; compType[c] = (int)ct;
                    off += VertexComponentTypes.GetSizeInBytes(ct);
                }
                int offW = compOff[1], offI = compOff[2], offN = compOff[3], typeN = compType[3], offT = compOff[6], typeT = compType[6];
                int nv = vd.VertexCount;
                var m = new Mesh { Tex = texKey, Kind = kind, P = new Vector3[nv], U = new Vector2[nv], N = new Vector3[nv], I = new int[ixs.Length] };
                var vb = vd.VertexBytes; var ids = g.BoneIds;
                int rigid = (int)((model.SkeletonBinding >> 24) & 0xFF);
                bool skinned = ((model.SkeletonBinding >> 8) & 0xFF) > 0;
                for (int i = 0; i < nv; i++)
                {
                    int o = i * stride;
                    var p = new Vector3(BitConverter.ToSingle(vb, o), BitConverter.ToSingle(vb, o + 4), BitConverter.ToSingle(vb, o + 8));
                    var n = offN >= 0 ? ReadVec3(vb, o + offN, typeN) : Vector3.UnitZ;
                    m.U[i] = offT >= 0 ? ReadVec2(vb, o + offT, typeT) : Vector2.Zero;
                    if (attach >= 0)
                    {   // a prop: in its bone's space
                        var am = skel.Abs[attach] * skel.Skin[attach];
                        m.P[i] = Affine(p, am); n = Vector3.TransformNormal(n, am);
                    }
                    else if (skinned && offW >= 0 && offI >= 0)
                    {
                        Vector3 sp = Vector3.Zero, sn = Vector3.Zero; float tw = 0;
                        for (int k = 0; k < 4; k++)
                        {
                            float w = vb[o + offW + k] / 255f;
                            if (w <= 0) continue;
                            int bi = vb[o + offI + k];
                            int bone = ids != null && ids.Length > 0 ? (bi < ids.Length ? ids[bi] : 0) : bi;
                            var sm = bone < skel.Skin.Length ? skel.Skin[bone] : Matrix.Identity;
                            sp += w * Affine(p, sm); sn += w * Vector3.TransformNormal(n, sm); tw += w;
                        }
                        if (tw > 0) { m.P[i] = sp / tw; n = sn; } else m.P[i] = p;
                    }
                    else
                    {   // not skinned: on its bone
                        var am = rigid > 0 && rigid < skel.Abs.Length ? skel.Abs[rigid] * skel.Skin[rigid] : Matrix.Identity;
                        m.P[i] = Affine(p, am); n = Vector3.TransformNormal(n, am);
                    }
                    m.N[i] = n.LengthSquared() > 1e-8f ? Vector3.Normalize(n) : Vector3.UnitZ;
                }
                for (int i = 0; i < ixs.Length; i++) m.I[i] = ixs[i] < nv ? ixs[i] : 0;
                outList.Add(m);
            }
        return outList;
    }

    static string TexKey(string coll, string texName) => JenkHash.GenHash(coll + "/" + texName).ToString("x8");

    // one part to <dir>/<name>.bin/.tex; returns its variations' texture keys (null: nothing written)
    static List<string> WritePedPart(PedFiles pf, string dir, string texDir, string name, string coll, string drawableFile, IList<string> varTex, PedSkel skel, int attach, ref long bytes)
    {
        if (!pf.Files.TryGetValue(coll + "/" + drawableFile, out var fe)) return null;
        DrawableBase d = RpfFile.GetFile<YddFile>(fe)?.Drawables?.FirstOrDefault();
        if (d == null) return null;
        var keys = varTex.Select(t => TexKey(coll, t)).ToList();
        var own = new Dictionary<string, Texture>();
        var meshes = PedMeshes(d, skel, "", keys.Count > 0 ? keys[0] : "", own, attach);
        if (meshes.Count == 0) return null;
        // textures: every variation's (each its own .ytd), then the drawable's own
        var files = new List<(string key, string file)>();
        for (int t = 0; t < varTex.Count; t++)
        {
            string file = keys[t] + ".p.bc1", path = Path.Combine(texDir, file);
            if (!File.Exists(path))
            {
                if (!pf.Files.TryGetValue(coll + "/" + varTex[t] + ".ytd", out var tf)) continue;
                try
                {
                    var td = RpfFile.GetFile<YtdFile>(tf)?.TextureDict;
                    var tx = td?.Lookup(JenkHash.GenHash(varTex[t])) ?? td?.Textures?.data_items?.FirstOrDefault();
                    if (tx?.Data == null) continue;
                    File.WriteAllBytes(path, EncodeTexture(tx, TexPed));
                }
                catch { continue; }
            }
            files.Add((keys[t], file));
        }
        foreach (var (k, tx) in own)
        {
            string file = k + ".p.bc1", path = Path.Combine(texDir, file);
            if (!File.Exists(path)) try { File.WriteAllBytes(path, EncodeTexture(tx, TexPed)); } catch { continue; }
            files.Add((k, file));
        }
        var batches = new Dictionary<(string, string), List<Batch>>();
        var tile = new TileData();
        foreach (var m in meshes)
        {
            var key = (m.Tex, m.Kind);
            if (!batches.TryGetValue(key, out var list)) batches[key] = list = new List<Batch> { new Batch { Tex = m.Tex, Kind = m.Kind } };
            var b = list[^1];
            if (b.P.Count + m.P.Length > 65535) list.Add(b = new Batch { Tex = m.Tex, Kind = m.Kind });
            int baseV = b.P.Count;
            for (int i = 0; i < m.P.Length; i++) { b.P.Add(m.P[i]); b.U.Add(m.U[i]); b.N.Add(m.N[i]); tile.Z0 = Math.Min(tile.Z0, m.P[i].Z); tile.Z1 = Math.Max(tile.Z1, m.P[i].Z); }
            foreach (int i in m.I) b.I.Add(baseV + i);
        }
        var texNames = files.Select(f => f.key).ToHashSet();
        if (keys.Count > 0) texNames.Add(keys[0]);
        bytes += WriteTile(Path.Combine(dir, name + ".bin"), 0, 0, tile, batches.Values.SelectMany(l => l), texNames);
        bytes += WritePackFrom(Path.Combine(dir, name + ".tex"), texDir, files);
        return keys;
    }

    // the game's own numbering of one component (or prop anchor), from LocalOnline's dumpclothes: each slot's
    // name hash is a shop item (collection, local index); slots without one (the base ped's, a few unsold
    // drawables) continue the slot before them, or lead into the one after. Slots nothing explains stay null.
    static List<PedPart> GameOrder(List<PedPart> ours, List<uint> hashes, Dictionary<uint, (string coll, int comp, int local)> shop)
    {
        var byKey = new Dictionary<(string, int), PedPart>();
        foreach (var p in ours) byKey.TryAdd((p.Coll, p.Local), p);
        string baseColl = ours.Count > 0 ? ours[0].Coll : "";
        var key = new (string coll, int local)?[hashes.Count];
        for (int i = 0; i < hashes.Count; i++)
            if (hashes[i] != 0 && shop.TryGetValue(hashes[i], out var it) && byKey.ContainsKey((it.coll, it.local))) key[i] = (it.coll, it.local);
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < hashes.Count; i++)
            {
                if (key[i] != null) continue;
                if (i > 0 && key[i - 1] is var (pc, pl) && byKey.ContainsKey((pc, pl + 1))) key[i] = (pc, pl + 1);
                else if (i + 1 < hashes.Count && key[i + 1] is var (nc, nl) && nl > 0 && byKey.ContainsKey((nc, nl - 1))) key[i] = (nc, nl - 1);
                else if (pass == 1 && !key.Take(i).Any(k => k != null) && byKey.ContainsKey((baseColl, i))) key[i] = (baseColl, i);
            }
        return key.Select(k => k is var (c, l) ? byKey[(c, l)] : null).ToList();
    }

    // the shop items: unique name hash -> (collection, component or 100 + prop anchor, local index)
    static Dictionary<uint, (string coll, int comp, int local)> ShopItems(PedFiles pf)
    {
        var items = new Dictionary<uint, (string, int, int)>();
        string[] compTypes = { "HEAD", "BERD", "HAIR", "UPPR", "LOWR", "HAND", "FEET", "TEEF", "ACCS", "TASK", "DECL", "JBIB" };
        foreach (var fe in pf.ShopMetas)
        {
            XDocument xml;
            try { xml = XDocument.Parse(Encoding.UTF8.GetString(fe.File.ExtractFile(fe)).TrimStart('\uFEFF')); } catch { continue; }
            if (xml.Root?.Name.LocalName != "ShopPedApparel") continue;
            string coll = (xml.Root.Element("fullDlcName")?.Value ?? xml.Root.Element("pedName")?.Value ?? "").Trim().ToLowerInvariant();
            foreach (var it in xml.Root.Element("pedComponents")?.Elements("Item") ?? Enumerable.Empty<XElement>())
            {
                string name = it.Element("uniqueNameHash")?.Value?.Trim() ?? "";
                string ct = (it.Element("eCompType")?.Value ?? "").Replace("PV_COMP_", "");
                int comp = Array.IndexOf(compTypes, ct);
                int local = int.TryParse(it.Element("localDrawableIndex")?.Attribute("value")?.Value, out var l) ? l
                          : int.TryParse(it.Element("drawableIndex")?.Attribute("value")?.Value, out var l2) ? l2 : -1;
                if (name != "" && comp >= 0 && local >= 0) items[JenkHash.GenHash(name.ToLowerInvariant())] = (coll, comp, local);
            }
            foreach (var it in xml.Root.Element("pedProps")?.Elements("Item") ?? Enumerable.Empty<XElement>())
            {
                string name = it.Element("uniqueNameHash")?.Value?.Trim() ?? "";
                string ap = (it.Element("eAnchorPoint")?.Value ?? "").Replace("ANCHOR_", "");
                int a = ap switch { "HEAD" => 0, "EYES" => 1, "EARS" => 2, "MOUTH" => 3, "LEFT_HAND" => 4, "RIGHT_HAND" => 5, "LEFT_WRIST" => 6, "RIGHT_WRIST" => 7, "HIP" => 8, _ => -1 };
                int local = int.TryParse(it.Element("localPropIndex")?.Attribute("value")?.Value, out var l) ? l
                          : int.TryParse(it.Element("propIndex")?.Attribute("value")?.Value, out var l2) ? l2 : -1;
                if (name != "" && a >= 0 && local >= 0) items[JenkHash.GenHash(name.ToLowerInvariant())] = (PropColl(coll), 100 + a, local);
            }
        }
        return items;
    }

    // ---- peds3d <out dir> [scan] [m|f] [comp=<n>] [max=<n>]
    public static int Peds(string gta, string outDir, string[] opts)
    {
        bool scanOnly = opts.Contains("scan");
        var pf = ScanPeds(gta);
        Console.WriteLine($"{pf.Ymts.Count} freemode ymts, {pf.Files.Count} files; skeletons {pf.SkelM?.Path} / {pf.SkelF?.Path}");
        foreach (var g in new[] { "m", "f" })
        {
            string model = g == "m" ? "mp_m_freemode_01" : "mp_f_freemode_01";
            var colls = PedCollections(pf, model);
            var comps = ComponentParts(colls);
            var props = PropParts(colls);
            var orderOpt = opts.FirstOrDefault(x => x.StartsWith("order="));
            if (orderOpt != null)
            {
                var game = JsonDocument.Parse(File.ReadAllText(orderOpt[6..])).RootElement;
                if (game.TryGetProperty(model, out var gm))
                {
                    var shop = ShopItems(pf);
                    var gc = gm.GetProperty("comps"); var gp = gm.GetProperty("props");
                    for (int c = 0; c < 12; c++) comps[c] = GameOrder(comps[c], gc[c].EnumerateArray().Select(x => x.GetUInt32()).ToList(), shop);
                    for (int a = 0; a < props.Length; a++) props[a] = a < gp.GetArrayLength() ? GameOrder(props[a], gp[a].EnumerateArray().Select(x => x.GetUInt32()).ToList(), shop) : new List<PedPart>();
                    Console.WriteLine($"{model}: in the game's order; unexplained slots per component: {string.Join(" ", comps.Select(c => c.Count(p => p == null)))}, props: {string.Join(" ", props.Select(p => p.Count(x => x == null)))}");
                }
            }
            var probe = opts.FirstOrDefault(x => x.StartsWith("probe=" + g + "_"));
            if (probe != null)
            {   // what one part's .ydd holds (probe=<m|f>_<comp>_<slot>)
                var pp = probe[6..].Split('_'); var part = comps[int.Parse(pp[1])][int.Parse(pp[2])];
                string f = part.Coll + "/" + part.Data.GetDrawableName() + ".ydd";
                Console.WriteLine($"probe {probe[6..]}: {f} found={pf.Files.ContainsKey(f)}");
                foreach (var c in pf.AllCopies.GetValueOrDefault(f) ?? new()) Console.WriteLine($"  copy {c.Path} {c.FileSize}{(c == pf.Files[f] ? " (used)" : "")}");
                Console.WriteLine($"  {pf.AllCopies.Count(kv => kv.Value.Count > 1)} files have more than one copy");
                if (pf.Files.TryGetValue(f, out var pfe))
                {
                    var ydd = RpfFile.GetFile<YddFile>(pfe);
                    foreach (var dr in ydd?.Drawables ?? Array.Empty<Drawable>())
                    {
                        Console.WriteLine($"  drawable {dr.Name}");
                        var dm = dr.DrawableModels;
                        foreach (var (lod, ms) in new[] { ("High", dm?.High), ("Med", dm?.Med), ("Low", dm?.Low), ("VLow", dm?.VLow) })
                            if (ms != null) Console.WriteLine($"    {lod}: " + string.Join(" | ", ms.Select(mm => string.Join(",", (mm.Geometries ?? Array.Empty<DrawableGeometry>()).Select(gg => gg.VertexData?.VertexCount + ":" + ShaderName(gg.Shader))))));
                    }
                }
                continue;
            }
            Console.WriteLine($"{model}: {colls.Count} collections; drawables per component: {string.Join(" ", comps.Select(c => c.Count))}; props per anchor: {string.Join(" ", props.Select(p => p.Count))}");
            if (!scanOnly)
            {
                if (opts.Contains("m") && g != "m" || opts.Contains("f") && g != "f") continue;
                int onlyComp = opts.Where(x => x.StartsWith("comp=")).Select(x => int.Parse(x[5..])).DefaultIfEmpty(-1).First();
                int max = opts.Where(x => x.StartsWith("max=")).Select(x => int.Parse(x[4..])).DefaultIfEmpty(int.MaxValue).First();
                var skel = LoadSkel(g == "m" ? pf.SkelM : pf.SkelF);
                string dir = Path.Combine(outDir, "ped"), texDir = Path.Combine(outDir, "tex", "ped");
                Directory.CreateDirectory(dir); Directory.CreateDirectory(texDir);
                long bytes = 0; int done = 0, none = 0;
                var compIdx = new Dictionary<string, object>();
                for (int c = 0; c < 12; c++)
                {
                    if (onlyComp >= 0 && c != onlyComp) continue;
                    var list = new List<object>();
                    for (int i = 0; i < comps[c].Count && i < max; i++)
                    {
                        var p = comps[c][i];
                        if (p == null) { list.Add(null); none++; continue; }
                        var tex = Enumerable.Range(0, p.NumTex).Select(t => p.Data.GetTextureName(t)).ToList();
                        List<string> keys = null;
                        try { keys = WritePedPart(pf, dir, texDir, $"{g}_{c}_{i}", p.Coll, p.Data.GetDrawableName() + ".ydd", tex, skel, -1, ref bytes); }
                        catch (Exception ex) { Console.Error.WriteLine($"{g}_{c}_{i} {p.Coll}: {ex.Message}"); }
                        list.Add(keys);
                        if (keys == null) none++; else if (++done % 200 == 0) Console.WriteLine($"  {done} parts, {bytes / 1048576} MB");
                    }
                    compIdx[c.ToString()] = list;
                }
                var propIdx = new Dictionary<string, object>();
                for (int a = 0; a < props.Length && onlyComp < 0; a++)
                {
                    var list = new List<object>();
                    int bone = PropBones.TryGetValue(a, out var bn) && skel.ByName.TryGetValue(bn, out var bi) ? bi : -1;
                    for (int i = 0; i < props[a].Count && i < max && bone >= 0; i++)
                    {
                        var p = props[a][i];
                        if (p == null) { list.Add(null); none++; continue; }
                        List<string> keys = null;
                        try { keys = WritePedPart(pf, dir, texDir, $"p{g}_{a}_{i}", p.Coll, p.PropName + ".ydd", p.PropTex, skel, bone, ref bytes); }
                        catch (Exception ex) { Console.Error.WriteLine($"p{g}_{a}_{i} {p.Coll}: {ex.Message}"); }
                        list.Add(keys);
                        if (keys == null) none++; else done++;
                    }
                    propIdx[a.ToString()] = list;
                }
                string idxPath = Path.Combine(dir, "index.json");
                var all = File.Exists(idxPath) ? JsonSerializer.Deserialize<Dictionary<string, JsonElement>>(File.ReadAllText(idxPath))!.ToDictionary(k => k.Key, k => (object)k.Value) : new Dictionary<string, object>();
                all[g] = compIdx;
                if (onlyComp < 0) all["p" + g] = propIdx;
                File.WriteAllText(idxPath, JsonSerializer.Serialize(all));
                Console.WriteLine($"{model}: {done} parts written ({bytes / 1048576} MB), {none} without a model");
            }
            var verify = opts.FirstOrDefault(x => x.StartsWith("verify="));
            if (verify != null)
            {   // the game's own numbering (LocalOnline dumpclothes) against ours
                var game = JsonDocument.Parse(File.ReadAllText(verify[7..])).RootElement;
                if (!game.TryGetProperty(model, out var gm)) continue;
                var shop = ShopItems(pf);
                Console.WriteLine($"  {shop.Count} shop items from {pf.ShopMetas.Count} metas");
                var gc = gm.GetProperty("comps");
                for (int c = 0; c < 12; c++)
                {
                    var hashes = gc[c].EnumerateArray().Select(x => x.GetUInt32()).ToList();
                    int ok = 0, bad = 0, unknown = 0; var badList = new List<string>();
                    for (int i = 0; i < hashes.Count; i++)
                    {
                        if (hashes[i] == 0 || !shop.TryGetValue(hashes[i], out var it)) { unknown++; continue; }
                        if (i < comps[c].Count && comps[c][i] != null && comps[c][i].Coll == it.coll && comps[c][i].Local == it.local) ok++;
                        else { bad++; if (badList.Count < 4) badList.Add($"{i}: game {it.coll.Replace(model + "_", "")}#{it.local}, ours {(i < comps[c].Count && comps[c][i] != null ? comps[c][i].Coll.Replace(model + "_", "") + "#" + comps[c][i].Local : "-")}"); }
                    }
                    Console.WriteLine($"  comp {c}: game {hashes.Count}, ours {comps[c].Count}; match {ok}, differ {bad}, no shop item {unknown}" + (badList.Count > 0 ? "  e.g. " + string.Join(" | ", badList) : ""));
                }
                var gp = gm.GetProperty("props");
                for (int a = 0; a < props.Length && a < gp.GetArrayLength(); a++)
                {
                    var hashes = gp[a].EnumerateArray().Select(x => x.GetUInt32()).ToList();
                    if (hashes.Count == 0 && props[a].Count == 0) continue;
                    int ok = 0, bad = 0, unknown = 0; var badList = new List<string>();
                    for (int i = 0; i < hashes.Count; i++)
                    {
                        if (hashes[i] == 0 || !shop.TryGetValue(hashes[i], out var it)) { unknown++; continue; }
                        if (i < props[a].Count && props[a][i] != null && props[a][i].Coll == it.coll && props[a][i].Local == it.local) ok++;
                        else { bad++; if (badList.Count < 4) badList.Add($"{i}: game {it.coll}#{it.local}, ours {(i < props[a].Count && props[a][i] != null ? props[a][i].Coll + "#" + props[a][i].Local : "-")}"); }
                    }
                    Console.WriteLine($"  prop {a}: game {hashes.Count}, ours {props[a].Count}; match {ok}, differ {bad}, no shop item {unknown}" + (badList.Count > 0 ? "  e.g. " + string.Join(" | ", badList) : ""));
                }
                continue;
            }
            if (scanOnly)
            {
                foreach (var (coll, _) in colls) Console.WriteLine($"  {pf.Ymts[coll].order,4} {coll}  {pf.Ymts[coll].fe.Path}");
                foreach (int c in new[] { 4, 6, 11 })
                {   // where each collection's range starts in this component
                    var starts = new List<string>(); string last = "";
                    for (int i = 0; i < comps[c].Count; i++) if (comps[c][i].Coll != last) { last = comps[c][i].Coll; starts.Add($"{i}:{last.Replace(model + "_", "")}"); }
                    Console.WriteLine($"  comp {c}: " + string.Join(" ", starts));
                }
                int missing = 0, have = 0; var missBy = new Dictionary<string, int>();
                for (int c = 0; c < 12; c++)
                    foreach (var p in comps[c])
                    {
                        string f = p.Coll + "/" + p.Data.GetDrawableName() + ".ydd";
                        if (pf.Files.ContainsKey(f)) have++; else { missing++; missBy[p.Coll + " " + c] = missBy.GetValueOrDefault(p.Coll + " " + c) + 1; }
                    }
                Console.WriteLine($"  ydd found {have}, missing {missing}");
                Console.WriteLine("  missing by collection/component: " + string.Join(", ", missBy.OrderByDescending(x => x.Value).Take(25).Select(x => x.Key + "=" + x.Value)));
                var sample = pf.Files.Keys.Where(k => k.StartsWith(model + "_male_heist/berd") || k.StartsWith(model + "_mp_m_heist_01/uppr") || k.StartsWith(model + "_mp_m_gunrunning_hair_01/")).Take(40);
                Console.WriteLine("  e.g. " + string.Join(", ", sample));
            }
        }
        return 0;
    }
}
