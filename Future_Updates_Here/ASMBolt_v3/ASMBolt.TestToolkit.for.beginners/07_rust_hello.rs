// Rust with inline assembly (x86-64)
use std::arch::asm;

fn main() {
    let mut value: u64 = 41;
    unsafe {
        asm!("inc {0}", inout(reg) value);
    }
    println!("value = {value}");
}
