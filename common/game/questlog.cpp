#include "questlog.h"
#include "serialize.h"
#include <Tempest/Log>
#include <algorithm>

QuestLog::QuestLog() {
  }

QuestLog::Quest &QuestLog::add(std::string_view name, Section s) {
  if(auto m = find(name))
    return *m;
  Quest q;
  q.name    = name;
  q.section = s;
  quests.emplace_back(q);
  return quests.back();
  }

void QuestLog::setStatus(std::string_view name, QuestLog::Status s) {
  auto m = find(name);
  if(m==nullptr && s==Status::Obsolete)
    return;
  auto& q  = add(name,Mission);
  q.status = s;
  }

void QuestLog::addEntry(std::string_view name, std::string_view entry) {
  if(auto m = find(name))
    m->entry.emplace_back(entry);
  else
    Tempest::Log::i("ARCHWATCH journal missing topic=", name);
  }

void QuestLog::checkStatus(std::string_view mission, std::string_view name, int expected) const {
  if(name.empty() || expected < 0 || expected > int(Status::Obsolete))
    return;
  int actual = 0;
  for(auto& q : quests)
    if(q.name==name && q.section==Mission) {
      actual = int(q.status);
      break;
      }
  if(actual == expected || (actual == 0 && expected == int(Status::Obsolete)))
    return;
  Tempest::Log::i("ARCHWATCH status mission=", mission, " script=", expected, " journal=", actual);
  }

void QuestLog::moveToTop(std::string_view name) {
  // GameMenu traverses the list backwards.
  auto it = std::find_if(quests.begin(),quests.end(),[name](const Quest& q) { return q.name == name; });
  if(it != quests.end())
    std::rotate(it, it + 1, quests.end());
  }

QuestLog::Quest *QuestLog::find(std::string_view name) {
  for(auto& i:quests)
    if(i.name==name)
      return &i;
  return nullptr;
  }

void QuestLog::save(Serialize &fout) {
  uint32_t sz=uint32_t(quests.size());
  fout.write(sz);
  for(auto& i:quests){
    fout.write(i.name,uint8_t(i.section),uint8_t(i.status),i.entry);
    }
  }

void QuestLog::load(Serialize &fin) {
  uint32_t sz=0;
  fin.read(sz);
  quests.resize(sz);

  for(auto& i:quests){
    fin.read(i.name,reinterpret_cast<uint8_t&>(i.section),reinterpret_cast<uint8_t&>(i.status),i.entry);
    }
  }
