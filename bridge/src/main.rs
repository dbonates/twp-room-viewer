mod parser;
use adventure_core::project::{Project,pack_series_paths,read_pack_index,is_binary_dictionary,read_binary_dictionary};
use parser::{Val,parse_relaxed};
use std::{path::Path,io::{self,Write}};
fn json(v: Val) -> serde_json::Value { match v {
 Val::Dict(d) => d.into_iter().map(|(k,v)|(k,json(v))).collect(),
 Val::List(a) => a.into_iter().map(json).collect(),
 Val::Str(s) => s.into(),
 Val::Bare(s) => serde_json::from_str(&s).unwrap_or(s.into())
}}
fn run() -> Result<(),Box<dyn std::error::Error>> {
 let a: Vec<String> = std::env::args().collect();
 if a.len()<3 {return Err("expected list|read INPUT [RESOURCE]".into());}
 let input=Path::new(&a[2]);
 let loose=input.extension().is_some_and(|s|s.eq_ignore_ascii_case("wimpy"));
 let (root,packs)=if loose {
  let parent=input.parent().ok_or("Wimpy has no parent directory")?;
  let root=if parent.file_name().is_some_and(|s|s.eq_ignore_ascii_case("Wimpy")){parent.parent().unwrap_or(parent)}else{parent};
  (root.to_path_buf(),Vec::new())
 } else {pack_series_paths(input)?};
 if a[1]=="list" {
  if loose { println!("{}",serde_json::to_string(&vec![input.file_name().ok_or("missing file name")?.to_string_lossy().to_string()])?); return Ok(()); }
  let mut names=std::collections::BTreeSet::new();
  for pack in packs { for r in read_pack_index(&root.join(pack))?.records { if r.name.to_ascii_lowercase().ends_with(".wimpy") { names.insert(r.name); } } }
  for folder in [&root, &root.join("Wimpy")] { if folder.is_dir() {for e in std::fs::read_dir(folder)? {let e=e?; let n=e.file_name().to_string_lossy().into_owned(); if n.to_ascii_lowercase().ends_with(".wimpy"){names.insert(n);}}} }
  println!("{}",serde_json::to_string(&names)?); return Ok(());
 }
 let mut project=if loose {Project::open(&root)?} else {Project::open_with_pack_series(input)?}; project.add_folder("Wimpy");
 let name=a.get(3).ok_or("resource required")?; let bytes=if loose && input.file_name().is_some_and(|s|s==name.as_str()) {std::fs::read(input)?} else {project.read(name)?.bytes};
 if a[1]=="read" {io::stdout().write_all(&bytes)?;}
 else if a[1]=="dict" {let v=if is_binary_dictionary(&bytes){Val::from_binary(&read_binary_dictionary(&bytes)?)}else{parse_relaxed(std::str::from_utf8(&bytes)?)?}; println!("{}",json(v));}
 else {return Err("unknown operation".into())} Ok(())
}
fn main(){if let Err(e)=run(){eprintln!("{e}");std::process::exit(1)}}
