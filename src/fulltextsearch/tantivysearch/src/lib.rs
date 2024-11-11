mod search;
// use crate::*;
use search::SearchEngine;
use search::SearchResult;

#[::cxx::bridge]
mod ffi {
    extern "Rust" {
        type SearchEngine;
        pub fn write(&mut self, key : String,value : String);
        pub fn commit(&mut self);
        pub fn remove(&self ,key : String);
        pub fn remove_all(&self);
        pub fn search(&self, content : String , limit : usize) -> Vec<SearchResult>;
        pub fn fuzzy_search(&self, content : String , limit : usize) -> Vec<SearchResult>;
        fn new_search_engine(path: String)-> Box<SearchEngine>;
        fn load_search_engine(path: String) -> Box<SearchEngine>;
    }
    extern "Rust" {
        pub type SearchResult;
        pub fn get_title(&self) -> &String;
        pub fn get_score(&self) -> f32;
    }
}

fn new_search_engine(path: String) -> Box<SearchEngine> {
       Box::new(SearchEngine::new(path))
}
fn load_search_engine(path: String) -> Box<SearchEngine> {
    Box::new(SearchEngine::load(path))
}
