#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <type_traits>
// Caller owns memory and synchronization. No allocation, I/O or waits.
// Pin captures the existing range: append may use free slots but cannot
// overwrite a record needed by an ongoing export.
template<class T> class PepewHistory {
 static_assert(std::is_trivially_copyable<T>::value,"history requires POD data");
 uint8_t *storage=nullptr;
 size_t capacity_=0,count_=0,head_=0;
 uint64_t next_=0;
 bool pinned_=false;
 public:
 struct Range {uint64_t first,end;};
 void attach(void *p,size_t n){storage=static_cast<uint8_t*>(p);capacity_=p?n:0;count_=head_=0;next_=0;pinned_=false;}
 void *memory()const{return storage;}
 size_t capacity()const{return capacity_;}
 size_t count()const{return count_;}
 Range range()const{return {next_-count_,next_};}
 bool append(const T &record){
   if(!storage||!capacity_||(count_==capacity_&&pinned_))return false;
   size_t index;
   if(count_==capacity_){index=head_;head_=(head_+1)%capacity_;}
   else{index=(head_+count_)%capacity_;++count_;}
   memcpy(storage+index*sizeof(T),&record,sizeof(T));++next_;return true;
 }
 bool read(uint64_t seq,T &record)const{
   const Range r=range();
   if(seq<r.first||seq>=r.end||!capacity_)return false;
   const size_t index=(head_+size_t(seq-r.first))%capacity_;
   memcpy(&record,storage+index*sizeof(T),sizeof(T));return true;
 }
 bool pin(Range &r){
   if(pinned_||!count_)return false;
   pinned_=true;r=range();return true;
 }
 void unpin(){pinned_=false;}
 bool clear(){if(pinned_)return false;count_=head_=0;return true;}
};
inline uint32_t pepewHistoryDesired(uint8_t mode){
 switch(mode){case 1:return 10080;case 2:return 8640;case 3:case 4:return 3600;default:return 0;}
}
