// GodEye, the web view of GTA Local Online: the server and its desktop launcher in one exe.
//   GodEye.exe                     start the server (and the tunnel, if configured) and open the GodEye window; closing
//                                  the window stops everything it started. Settings: GodEye.ini (launcher.rs)
//   GodEye --server [godeye.json]  only the server, until it is stopped (the default on Linux)
//   GodEye users <file> add <name> <role> | remove <name> | list      accounts, from a console (the password on stdin)
//   GodEye.exe --gpus              the graphics cards, to pick one for gpu= in GodEye.ini
#![cfg_attr(all(windows, not(test)), windows_subsystem = "windows")]
use godeye::{auth, serve, util};
#[cfg(windows)]
use godeye::launcher;
use std::path::Path;

fn users(args: &[String]) -> Result<String, String> {
    const HOW: &str = "usage: GodEye users <users.json> add <name> <HACKER|DISPATCH|OPERATOR|ADMIN> | remove <name> | list";
    let a: Vec<&str> = args.iter().map(String::as_str).collect();
    let (file, rest) = a.split_first().ok_or(HOW)?;
    let mut u = auth::Users::load(file.into());
    match rest {
        ["list"] => Ok(u.public_list().as_array().into_iter().flatten().map(|x| format!("{}\t{}", util::text(x, "name"), util::text(x, "role"))).collect::<Vec<_>>().join("\n")),
        ["remove", name] => Ok(if u.remove(name) { format!("{name} removed") } else { format!("no user {name}") }),
        ["add", name, role] => {
            let role = auth::Role::parse(role).ok_or(HOW)?;
            eprint!("password for {name}: ");
            let mut p = String::new();
            std::io::stdin().read_line(&mut p).map_err(|e| e.to_string())?;
            let p = p.trim_end_matches(['\r', '\n']);
            auth::check_new(name, p)?;
            if u.get(name).is_some() { u.set_role(name, role); u.set_password(name, auth::new_hash(p)); } else { u.create(name, role, auth::new_hash(p))?; }
            Ok(format!("{name} saved as {}", role.name()))
        }
        _ => Err(HOW.into()),
    }
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let first = args.first().map(String::as_str).unwrap_or("");
    #[cfg(windows)]
    if !matches!(first, "--server" | "users") { return launcher::run(first == "--gpus"); }
    #[cfg(windows)]
    launcher::console();
    let r = if first == "users" { users(&args[1..]).map(|t| println!("{t}")) }
        else { serve(Path::new(args.get(1).map(String::as_str).unwrap_or("godeye.json"))) };
    if let Err(e) = r { eprintln!("{e}"); std::process::exit(1); }
}
