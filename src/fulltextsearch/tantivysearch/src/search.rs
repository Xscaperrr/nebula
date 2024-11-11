use std::fs;
use std::path::Path;
use tantivy::{doc, Index, IndexReader, IndexWriter, TantivyDocument, Term, Score};
use tantivy::collector::TopDocs;
use tantivy::indexer::NoMergePolicy;
use tantivy::query::{FuzzyTermQuery, TermQuery, QueryParser};
use tantivy::schema::{Field, IndexRecordOption, Schema, STORED, STRING, TextFieldIndexing, TextOptions, Value};
use std::sync::{Arc, RwLock};

pub struct SearchResult {
    title: String,
    score : Score
}

impl SearchResult{
    pub fn get_title(&self) -> &String{
        let title =&self.title;
        title
    }
    pub fn get_score(&self) -> Score{
        self.score
    }
}
pub struct SearchEngine {
    index_writer: Arc<RwLock<IndexWriter>>,
    title : Field,
    body : Field,
    index_reader: IndexReader,
    index :Index
}
impl SearchEngine {
    pub fn new(index_path: String) -> SearchEngine {
        let path = Path::new(index_path.as_str());
        if path.exists(){
            fs::remove_dir_all(path).unwrap();
        }
        fs::create_dir_all(path).unwrap();
        let mut schema_builder = Schema::builder();
        let body_options = TextOptions::default()
            .set_indexing_options(
                TextFieldIndexing::default()
                    .set_tokenizer("jieba")
                    .set_index_option(IndexRecordOption::WithFreqsAndPositions));

        schema_builder.add_text_field("title", STRING | STORED);
        schema_builder.add_text_field("body", body_options);
        let schema = schema_builder.build();
        let index = Index::create_in_dir(path, schema.clone()).unwrap();
        let tokenizer = tantivy_jieba::JiebaTokenizer {};
        index.tokenizers()
            .register("jieba", tokenizer);
        let title = schema.get_field("title").unwrap();
        let body = schema.get_field("body").unwrap();
        let index_writer: Arc<RwLock<IndexWriter>> = Arc::new(RwLock::new(index.writer(50_000_000).unwrap()));
        index_writer.read().unwrap().set_merge_policy(Box::new(NoMergePolicy));
        let index_reader = index.reader().unwrap();
        SearchEngine {
            index_writer,
            title,
            body,
            index_reader,
            index
        }
    }
    pub fn load(index_path: String) -> SearchEngine{
        let index = Index::open_in_dir(index_path).unwrap();
        let tokenizer = tantivy_jieba::JiebaTokenizer {};
        index.tokenizers()
            .register("jieba", tokenizer);
        let schema = index.schema();
        let index_writer: Arc<RwLock<IndexWriter>> = Arc::new(RwLock::new(index.writer(50_000_000).unwrap()));
        index_writer.read().unwrap().set_merge_policy(Box::new(NoMergePolicy));
        let index_reader = index.reader().unwrap();
        let title = schema.get_field("title").unwrap();
        let body = schema.get_field("body").unwrap();
        SearchEngine {
            index_writer,
            title,
            body,
            index_reader,
            index
        }
    }
    pub fn write(&self, key : String,value : String) {
        self.index_writer.read().unwrap().add_document(doc!(
            self.title => key,
            self.body => value
        )).unwrap();
    }
    pub fn remove(&self, key : String){
        self.index_writer.read().unwrap().delete_term(Term::from_field_text( self.title,key.as_str()));
    }
    pub fn remove_all(&self){
            self.index_writer.read().unwrap().delete_all_documents().unwrap();
        }
    pub fn commit(&mut self){
        self.index_writer.write().unwrap().commit().unwrap();
    }
    pub fn search(&self, content : String , limit : usize) -> Vec<SearchResult> {
        let searcher = self.index_reader.searcher();
        let query_parser = QueryParser::for_index(&self.index, vec![self.body]);
        let query = query_parser.parse_query(content.as_str()).unwrap();
        let top_docs = searcher.search(&query, &TopDocs::with_limit(limit)).unwrap();
        let mut res = Vec::new();
        for (score, doc_address) in top_docs {
            let retrieved_doc: TantivyDocument = searcher.doc(doc_address).unwrap();
            let title =  retrieved_doc.field_values().first().unwrap().value().as_str().unwrap().to_string();
            res.push(SearchResult{title,score});
        }
        res
    }
    pub fn fuzzy_search(&self, content : String , limit : usize) -> Vec<SearchResult> {
        let term = Term::from_field_text(self.body, content.as_str());
        let searcher = self.index_reader.searcher();
        let term_query = FuzzyTermQuery::new(term, 2, true);
        let top_docs = searcher.search(&term_query, &TopDocs::with_limit(limit)).unwrap();
        let mut res = Vec::new();
        for (score, doc_address) in top_docs {
            let retrieved_doc: TantivyDocument = searcher.doc(doc_address).unwrap();
            let title =  retrieved_doc.field_values().first().unwrap().value().as_str().unwrap().to_string();
            res.push(SearchResult{title,score});
        }
        res
    }
}