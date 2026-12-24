//! Packs the game server, its settings and GodEye's page into the app, so a host needs one file.
use std::{fs, io::Write, path::{Path, PathBuf}};
fn walk(d: &Path, out: &mut Vec<PathBuf>) { for e in fs::read_dir(d).into_iter().flatten().flatten() { let p = e.path(); if p.is_dir() { walk(&p, out) } else { out.push(p) } } }
fn main() {
    let mut raw = vec![];
    for (root, to) in [("../payload/host", "server"), ("../../godeye/frontend", "godeye/frontend")] {
        let mut files = vec![];
        walk(Path::new(root), &mut files);
        files.sort();
        for f in files {
            let name = format!("{to}/{}", f.strip_prefix(root).unwrap().to_string_lossy().replace('\\', "/"));
            let b = fs::read(&f).unwrap();
            raw.extend((name.len() as u32).to_le_bytes()); raw.extend(name.as_bytes()); raw.extend((b.len() as u32).to_le_bytes()); raw.extend(&b);
        }
        println!("cargo:rerun-if-changed={root}");
    }
    let mut z = flate2::write::DeflateEncoder::new(vec![], flate2::Compression::best());
    z.write_all(&raw).unwrap();
    fs::write(Path::new(&std::env::var("OUT_DIR").unwrap()).join("host.pack"), z.finish().unwrap()).unwrap();
    println!("cargo:rerun-if-changed=../icons/host.ico");
    if std::env::var("CARGO_CFG_WINDOWS").is_ok() {
        let mut r = winresource::WindowsResource::new();
        r.set_icon("../icons/host.ico").set("ProductName", "Local Online Host").set("FileDescription", "Local Online Host");
        r.compile().unwrap();
    }
}
