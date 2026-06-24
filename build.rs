fn main() {
    embuild::espidf::sysenv::output();

    // libbt.a is compiled (CONFIG_BT_ENABLED=y) but embuild's ldgen dependency
    // graph doesn't automatically include it even when a component REQUIRES bt.
    // Add it explicitly so the BLE mouse symbols resolve.
    // libbt.a is compiled but excluded from ldgen's link graph.
    // Find it by locating the esp-idf-sys build dir (sibling of our OUT_DIR).
    // OUT_DIR = .../debug/build/cnc-esp32p4-{hash}/out
    // Two parent()s reach debug/build/ where all per-crate build dirs live.
    let out_dir = std::env::var("OUT_DIR").unwrap();
    let build_dir_root = std::path::Path::new(&out_dir)
        .parent().unwrap() // cnc-esp32p4-{hash}/
        .parent().unwrap(); // debug/build/
    // These 5 libs are needed for BLE (NimBLE + HCI transport via esp-hosted)
    // but embuild's ldgen traversal misses them when a custom component REQUIRES bt.
    // The working reference is ble_mouse_test/build/ldgen_libraries.
    const BT_LIBS: &[&str] = &[
        "bt/libbt.a",
        "espressif__esp_hosted/libespressif__esp_hosted.a",
        "espressif__esp_wifi_remote/libespressif__esp_wifi_remote.a",
        "espressif__eppp_link/libespressif__eppp_link.a",
        "espressif__esp_serial_slave_link/libespressif__esp_serial_slave_link.a",
    ];
    if let Ok(entries) = std::fs::read_dir(build_dir_root) {
        for entry in entries.flatten() {
            let name = entry.file_name();
            if name.to_string_lossy().starts_with("esp-idf-sys-") {
                let idf = entry.path().join("out/build/esp-idf");
                for rel in BT_LIBS {
                    let lib = idf.join(rel);
                    if lib.exists() {
                        println!("cargo:rustc-link-arg={}", lib.display());
                    }
                }
                break;
            }
        }
    }

    // Always re-run when build.rs itself changes (cargo stops watching files
    // when any rerun-if-changed is emitted, so we must list build.rs explicitly).
    println!("cargo:rerun-if-changed=build.rs");

    // Track component sources in this repo.
    for entry in std::fs::read_dir("components").unwrap().flatten() {
        let path = entry.path();
        if path.extension().map_or(false, |e| e == "cpp" || e == "c" || e == "h") {
            println!("cargo:rerun-if-changed={}", path.display());
        }
    }

    // Track vanilla-conquer sources so cargo reruns the IDF build when they change.
    let vc_dirs = [
        "../vanilla-conquer/common",
        "../vanilla-conquer/tiberiandawn",
    ];
    for dir in &vc_dirs {
        if let Ok(rd) = std::fs::read_dir(dir) {
            for entry in rd.flatten() {
                let path = entry.path();
                if path.extension().map_or(false, |e| e == "cpp" || e == "c" || e == "h") {
                    println!("cargo:rerun-if-changed={}", path.display());
                }
            }
        }
    }
}
