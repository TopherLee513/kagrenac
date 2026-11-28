#include "keening/tes3/record_parser.hpp"
#include "keening/tes3/record_registry.hpp"
#include "keening/core/esm_reader.hpp"
#include <iostream>
#include <set>
int main(int argc,char**argv){if(argc<2){std::cerr<<"usage: tes3_semantic_coverage_test plugin...\n";return 2;}for(int a=1;a<argc;++a){keening::ESMReader r;if(!r.load(argv[a])){std::cerr<<argv[a]<<": "<<r.last_error()<<"\n";return 1;}keening::tes3::WorldData w;keening::tes3::RecordParser p;if(!p.parse_all(r,w)){std::cerr<<argv[a]<<": semantic dispatch failed\n";return 1;}if(w.total_records!=r.get_records().size()){std::cerr<<argv[a]<<": record count mismatch\n";return 1;}std::set<std::string> types;for(auto& rec:r.get_records())types.insert(rec.type);for(auto& t:types)if(!keening::tes3::tes3_record_registry().has(t)){std::cerr<<argv[a]<<": unregistered type "<<t<<"\n";return 1;}std::cout<<argv[a]<<": "<<r.get_records().size()<<" records, "<<types.size()<<" types, semantic dispatch PASS\n";}return 0;}
