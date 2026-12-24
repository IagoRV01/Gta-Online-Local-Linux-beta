//! Packs the mod's files into the launcher (from apps/payload/friend, which scripts/apps_payload.sh fills with tested builds)
//! and reads the protocol version out of the C++ header, so the launcher can tell when a server is of another version.
use std::{fs, io::Write, path::{Path, PathBuf}};
fn walk(d: &Path, out: &mut Vec<PathBuf>) { for e in fs::read_dir(d).into_iter().flatten().flatten() { let p = e.path(); if p.is_dir() { walk(&p, out) } else { out.push(p) } } }
fn main() {
    let root = Path::new("../payload/friend");
    let (mut files, mut raw) = (vec![], vec![]);
    walk(root, &mut files);
    files.sort();
    for f in &files {
        let name = f.strip_prefix(root).unwrap().to_string_lossy().replace('\\', "/");
        let b = fs::read(f).unwrap();
        raw.extend((name.len() as u32).to_le_bytes()); raw.extend(name.as_bytes()); raw.extend((b.len() as u32).to_le_bytes()); raw.extend(&b);
    }
    let mut z = flate2::write::DeflateEncoder::new(vec![], flate2::Compression::best());
    z.write_all(&raw).unwrap();
    fs::write(Path::new(&std::env::var("OUT_DIR").unwrap()).join("mod.pack"), z.finish().unwrap()).unwrap();
    println!("cargo:rerun-if-changed=../payload/friend");
    let h = "../../shared/protocol/protocol.h";
    println!("cargo:rerun-if-changed={h}");
    let v = fs::read_to_string(h).unwrap();
    let v = v.split("kProtocolVersion = ").nth(1).and_then(|t| t.split(';').next()).unwrap();
    println!("cargo:rustc-env=PROTOCOL={v}");
    println!("cargo:rerun-if-changed=../icons/launcher.ico");
    if std::env::var("CARGO_CFG_WINDOWS").is_ok() {
        let mut r = winresource::WindowsResource::new();
        r.set_icon("../icons/launcher.ico").set("ProductName", "Local Online").set("FileDescription", "Local Online");
        r.compile().unwrap();
    }
}
