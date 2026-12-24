//! Names for what the telemetry only carries as numbers: vehicle and weapon model hashes, zone codes.
use std::collections::HashMap;

/// GTA's model/weapon hash (Jenkins one-at-a-time over the lowercase name)
pub fn joaat(text: &str) -> u32 {
    let mut h: u32 = 0;
    for b in text.bytes() {
        h = h.wrapping_add(b.to_ascii_lowercase() as u32);
        h = h.wrapping_add(h << 10);
        h ^= h >> 6;
    }
    h = h.wrapping_add(h << 3);
    h ^= h >> 11;
    h.wrapping_add(h << 15)
}

const CLASSES: [&str; 23] = ["Compact", "Sedan", "SUV", "Coupe", "Muscle", "Sports Classic", "Sports", "Super", "Motorcycle", "Off-Road",
    "Industrial", "Utility", "Van", "Cycle", "Boat", "Helicopter", "Plane", "Service", "Emergency", "Military", "Commercial", "Train", "Open Wheel"];

pub struct Names { vehicles: HashMap<u32, (String, &'static str)>, weapons: HashMap<u32, String> }

impl Names {
    pub fn new(vehicles_txt: &str) -> Names {
        let mut vehicles = HashMap::new();
        for line in vehicles_txt.lines() {
            let mut p = line.trim().split(',');
            let model = p.next().unwrap_or("");
            if model.is_empty() { continue; }
            let cls = p.next().and_then(|c| c.parse::<usize>().ok()).and_then(|c| CLASSES.get(c)).copied().unwrap_or("");
            let mut name = model.to_string();
            name[..1].make_ascii_uppercase();
            vehicles.insert(joaat(model), (name, cls));
        }
        let mut weapons: HashMap<u32, String> = WEAPONS.split_whitespace().map(|w| {
            let (base, mk2) = match w.strip_suffix("_mk2") { Some(b) => (b, " Mk II"), None => (w, "") };
            let pretty: Vec<String> = base.split('_').map(|x| { let mut x = x.to_string(); if !x.is_empty() { x[..1].make_ascii_uppercase(); } x }).collect();
            (joaat(&format!("weapon_{w}")), pretty.join(" ") + mk2)
        }).collect();
        weapons.insert(joaat("gadget_parachute"), "Parachute".into());
        Names { vehicles, weapons }
    }
    pub fn vehicle_count(&self) -> usize { self.vehicles.len() }
    pub fn vehicle(&self, hash: u32) -> (String, &'static str) {
        self.vehicles.get(&hash).map(|(n, c)| (n.clone(), *c)).unwrap_or_else(|| (format!("0x{hash:X}"), ""))
    }
    pub fn weapon(&self, hash: u32) -> String {
        if hash == 0 { return String::new(); }
        self.weapons.get(&hash).cloned().unwrap_or_else(|| format!("0x{hash:X}"))
    }
}

/// Zone codes (popzone.ipl, GET_NAME_OF_ZONE) to the area names players know
pub fn zone_name(code: &str) -> Option<&'static str> { ZONES.binary_search_by_key(&code, |z| z.0).ok().map(|i| ZONES[i].1) }

const WEAPONS: &str = "unarmed knife nightstick hammer bat golfclub crowbar bottle dagger hatchet knuckle machete flashlight switchblade poolcue wrench battleaxe \
    stone_hatchet candycane stunrod pistol pistol_mk2 combatpistol appistol stungun stungun_mp pistol50 snspistol snspistol_mk2 heavypistol vintagepistol \
    flaregun marksmanpistol revolver revolver_mk2 doubleaction raypistol ceramicpistol navyrevolver gadgetpistol pistolxm3 tecpistol microsmg smg smg_mk2 \
    assaultsmg combatpdw machinepistol minismg raycarbine pumpshotgun pumpshotgun_mk2 sawnoffshotgun assaultshotgun bullpupshotgun musket heavyshotgun \
    dbshotgun autoshotgun combatshotgun assaultrifle assaultrifle_mk2 carbinerifle carbinerifle_mk2 advancedrifle specialcarbine specialcarbine_mk2 \
    bullpuprifle bullpuprifle_mk2 compactrifle militaryrifle heavyrifle tacticalrifle battlerifle mg combatmg combatmg_mk2 gusenberg sniperrifle \
    heavysniper heavysniper_mk2 marksmanrifle marksmanrifle_mk2 precisionrifle rpg grenadelauncher grenadelauncher_smoke minigun firework railgun \
    railgunxm3 hominglauncher compactlauncher rayminigun emplauncher snowlauncher grenade bzgas molotov stickybomb proxmine snowball pipebomb ball \
    smokegrenade flare acidpackage petrolcan fireextinguisher hazardcan fertilizercan hackingdevice";

const ZONES: [(&str, &str); 94] = [
    ("AIRP", "Los Santos International Airport"),
    ("ALAMO", "Alamo Sea"),
    ("ALTA", "Alta"),
    ("ARMYB", "Fort Zancudo"),
    ("BANHAMCA", "Banham Canyon Dr"),
    ("BANNING", "Banning"),
    ("BAYTRE", "Baytree Canyon"),
    ("BEACH", "Vespucci Beach"),
    ("BHAMCA", "Banham Canyon"),
    ("BRADP", "Braddock Pass"),
    ("BRADT", "Braddock Tunnel"),
    ("BURTON", "Burton"),
    ("CALAFB", "Calafia Bridge"),
    ("CANNY", "Raton Canyon"),
    ("CCREAK", "Cassidy Creek"),
    ("CHAMH", "Chamberlain Hills"),
    ("CHIL", "Vinewood Hills"),
    ("CHU", "Chumash"),
    ("CMSW", "Chiliad Mountain State Wilderness"),
    ("CYPRE", "Cypress Flats"),
    ("DAVIS", "Davis"),
    ("DELBE", "Del Perro Beach"),
    ("DELPE", "Del Perro"),
    ("DELSOL", "Puerto Del Sol"),
    ("DESRT", "Grand Senora Desert"),
    ("DOWNT", "Downtown"),
    ("DTVINE", "Downtown Vinewood"),
    ("EAST_V", "East Vinewood"),
    ("EBURO", "El Burro Heights"),
    ("ELGORL", "El Gordo Lighthouse"),
    ("ELYSIAN", "Elysian Island"),
    ("GALFISH", "Galilee"),
    ("GALLI", "Galileo Park"),
    ("GOLF", "GWC and Golfing Society"),
    ("GRAPES", "Grapeseed"),
    ("GREATC", "Great Chaparral"),
    ("HARMO", "Harmony"),
    ("HAWICK", "Hawick"),
    ("HORS", "Vinewood Racetrack"),
    ("HUMLAB", "Humane Labs and Research"),
    ("ISHEISTZONE", "Cayo Perico"),
    ("JAIL", "Bolingbroke Penitentiary"),
    ("KOREAT", "Little Seoul"),
    ("LACT", "Land Act Reservoir"),
    ("LAGO", "Lago Zancudo"),
    ("LDAM", "Land Act Dam"),
    ("LEGSQU", "Legion Square"),
    ("LMESA", "La Mesa"),
    ("LOSPUER", "La Puerta"),
    ("MIRR", "Mirror Park"),
    ("MORN", "Morningwood"),
    ("MOVIE", "Richards Majestic"),
    ("MTCHIL", "Mount Chiliad"),
    ("MTGORDO", "Mount Gordo"),
    ("MTJOSE", "Mount Josiah"),
    ("MURRI", "Murrieta Heights"),
    ("NCHU", "North Chumash"),
    ("NOOSE", "N.O.O.S.E."),
    ("OBSERV", "Galileo Observatory"),
    ("OCEANA", "Pacific Ocean"),
    ("PALCOV", "Paleto Cove"),
    ("PALETO", "Paleto Bay"),
    ("PALFOR", "Paleto Forest"),
    ("PALHIGH", "Palomino Highlands"),
    ("PALMPOW", "Palmer-Taylor Power Station"),
    ("PBLUFF", "Pacific Bluffs"),
    ("PBOX", "Pillbox Hill"),
    ("PROCOB", "Procopio Beach"),
    ("PROL", "North Yankton"),
    ("RANCHO", "Rancho"),
    ("RGLEN", "Richman Glen"),
    ("RICHM", "Richman"),
    ("ROCKF", "Rockford Hills"),
    ("RTRAK", "Redwood Lights Track"),
    ("SANAND", "San Andreas"),
    ("SANCHIA", "San Chianski Mountain Range"),
    ("SANDY", "Sandy Shores"),
    ("SKID", "Mission Row"),
    ("SLAB", "Stab City"),
    ("STAD", "Maze Bank Arena"),
    ("STRAW", "Strawberry"),
    ("TATAMO", "Tataviam Mountains"),
    ("TERMINA", "Terminal"),
    ("TEXTI", "Textile City"),
    ("TONGVAH", "Tongva Hills"),
    ("TONGVAV", "Tongva Valley"),
    ("VCANA", "Vespucci Canals"),
    ("VESP", "Vespucci"),
    ("VINE", "Vinewood"),
    ("WINDF", "Ron Alternates Wind Farm"),
    ("WVINE", "West Vinewood"),
    ("ZANCUDO", "Zancudo River"),
    ("ZP_ORT", "Port of South Los Santos"),
    ("ZQ_UAR", "Davis Quartz"),
];

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn hashes_and_names() {
        assert_eq!(joaat("adder"), 0xB779A091);
        let n = Names::new("adder,7\nsultan,6\n");
        assert_eq!(n.vehicle(joaat("sultan")), ("Sultan".to_string(), "Sports"));
        assert_eq!(n.vehicle(0x1234), ("0x1234".to_string(), ""));
        assert_eq!(n.weapon(joaat("weapon_pistol_mk2")), "Pistol Mk II");
        assert_eq!(n.weapon(joaat("weapon_stone_hatchet")), "Stone Hatchet");
        assert_eq!(n.weapon(0), "");
        assert_eq!(zone_name("LEGSQU"), Some("Legion Square"));
        assert!(ZONES.windows(2).all(|w| w[0].0 < w[1].0));
    }
}
