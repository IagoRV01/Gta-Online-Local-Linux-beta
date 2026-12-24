fn main() {
    // the exe's icon, and the one of its error boxes (godeye/launcher)
    if std::env::var("CARGO_CFG_WINDOWS").is_ok() {
        println!("cargo:rerun-if-changed=../launcher/godeye.ico");
        let mut r = winresource::WindowsResource::new();
        let has = |f: &str| std::path::Path::new(f).exists();
        r.set_icon_with_id(if has("../launcher/zorua.ico") { "../launcher/zorua.ico" } else { "../launcher/godeye.ico" }, "1");
        if has("../launcher/zorua-error.ico") { r.set_icon_with_id("../launcher/zorua-error.ico", "2"); }
        if let Err(e) = r.compile() { println!("cargo:warning=no icon in the exe: {e}"); }
    }
}
