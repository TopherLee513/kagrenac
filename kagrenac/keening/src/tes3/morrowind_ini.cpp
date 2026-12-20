/**
 * @file keening/src/tes3/morrowind_ini.cpp
 * @brief morrowind ini.
 */

#include "keening/tes3/morrowind_ini.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace keening::tes3 {
namespace {
std::string trim(std::string s) {
    auto not_space=[](unsigned char c){ return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}
}

bool MorrowindIni::load(const std::string& path) {
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf();
    return load_text(ss.str());
}

bool MorrowindIni::load_text(const std::string& text) {
    m_sections.clear(); m_comments.clear();
    std::string section;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string t=trim(line);
        if (t.empty() || t[0]==';' || t[0]=='#') { if(!t.empty()) m_comments.push_back(t); continue; }
        if (t.front()=='[' && t.back()==']') { section=trim(t.substr(1,t.size()-2)); continue; }
        auto eq=t.find('=');
        if(eq==std::string::npos) { m_comments.push_back(t); continue; }
        auto key=trim(t.substr(0,eq)); auto value=trim(t.substr(eq+1));
        if(!key.empty()) m_sections[section][key]=value;
    }
    return true;
}

bool MorrowindIni::save(const std::string& path) const {
    std::ofstream f(path); if(!f) return false;
    for(const auto& c:m_comments) f<<c<<'\n';
    for(const auto& [section,values]:m_sections){
        if(!section.empty()) f<<'['<<section<<"]\n";
        for(const auto& [key,value]:values) f<<key<<'='<<value<<'\n';
        f<<'\n';
    }
    return static_cast<bool>(f);
}

std::string MorrowindIni::get(const std::string& section,const std::string& key,const std::string& fallback) const {
    auto si=m_sections.find(section); if(si==m_sections.end()) return fallback;
    auto ki=si->second.find(key); return ki==si->second.end()?fallback:ki->second;
}

bool MorrowindIni::has(const std::string& section,const std::string& key) const {
    auto si=m_sections.find(section); return si!=m_sections.end() && si->second.find(key)!=si->second.end();
}
} // namespace keening::tes3
