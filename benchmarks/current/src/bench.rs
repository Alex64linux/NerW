use std::collections::HashMap;
use std::env;
use std::fs;
use std::process::Command;

fn main() {
    let args: Vec<String> = env::args().collect();
    let mode = args.get(1).map(String::as_str).unwrap_or("");
    match mode {
        "empty" => {}
        "print" => println!("ok"),
        "assign" => {
            let x: i64 = 1;
            std::hint::black_box(x);
        }
        "reassign" => {
            let mut x: i64 = 1;
            x = 2;
            std::hint::black_box(x);
        }
        "arith" => {
            let x: i64 = 10 - 3 + 5;
            std::hint::black_box(x);
        }
        "concat" => {
            let a = String::from("hi");
            let b = format!("{}{}", a, 5);
            println!("{}", b);
        }
        "cond" => {
            if 1 == 1 {
                println!("ok");
            }
        }
        "loop_1k" => {
            let mut s: i64 = 0;
            for _ in 0..1000 {
                s += 1;
            }
            println!("{}", s);
        }
        "loop_100k" => {
            let mut s: i64 = 0;
            for _ in 0..100_000 {
                s += 1;
            }
            println!("{}", s);
        }
        "nested_100" => {
            let mut s: i64 = 0;
            for _ in 0..100 {
                for _ in 0..100 {
                    s += 1;
                }
            }
            println!("{}", s);
        }
        "vars_1k" => {
            let mut env_map: HashMap<String, i64> = HashMap::with_capacity(1000);
            for i in 1..=1000 {
                env_map.insert(format!("v{}", i), i);
            }
            println!("{}", env_map["v1000"]);
        }
        "io_rw" => {
            let path = &args[2];
            fs::write(path, b"hello").unwrap();
            let data = fs::read_to_string(path).unwrap();
            println!("{}", data);
        }
        "proc" => {
            let st = Command::new("true").status().unwrap();
            if !st.success() {
                std::process::exit(1);
            }
        }
        _ => std::process::exit(2),
    }
}
