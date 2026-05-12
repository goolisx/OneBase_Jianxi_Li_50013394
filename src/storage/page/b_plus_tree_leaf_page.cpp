#include "onebase/storage/page/b_plus_tree_leaf_page.h"
#include <functional>
#include "onebase/common/exception.h"

namespace onebase {

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_LEAF_PAGE_TYPE::Init(int max_size) {
  SetPageType(IndexPageType::LEAF_PAGE);
  SetMaxSize(max_size);
  SetSize(0);
  next_page_id_ = INVALID_PAGE_ID;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_LEAF_PAGE_TYPE::KeyAt(int index) const -> KeyType {
  return array_[index].first;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_LEAF_PAGE_TYPE::ValueAt(int index) const -> ValueType {
  return array_[index].second;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_LEAF_PAGE_TYPE::KeyIndex(const KeyType &key, const KeyComparator &comparator) const -> int {
  // TODO(student): Binary search for the index of key
  // Find slot
  int i = 0;
  while(i<GetSize()){
    if(!comparator(array_[i].first, key )){ return i;}
    i += 1;
  }
  return GetSize();
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_LEAF_PAGE_TYPE::Lookup(const KeyType &key, ValueType *value,
                                         const KeyComparator &comparator) const -> bool {
  // TODO(student): Look up a key and return its associated value
  // Find key
  int p =KeyIndex(key, comparator);
  if(p < GetSize()&& !comparator(key, array_[p].first) && !comparator( array_[p].first, key)){
    *value = array_[p].second;
    return true;
  }

  return false;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_LEAF_PAGE_TYPE::Insert(const KeyType &key, const ValueType &value,
                                         const KeyComparator &comparator) -> int {
  // TODO(student): Insert a key-value pair in sorted order
  // Find slot
  int p =KeyIndex(key, comparator);
  if(p < GetSize()&& !comparator(key, array_[p].first) && !comparator( array_[p].first, key)){return GetSize();}
  int i = GetSize();
  // Shift right
  while(i>p){
    array_[i] = array_[i-1];
    i -= 1;
  }
  // Add entry
  array_[p].first = key;
  array_[p].second = value;
  IncreaseSize(1);
  return GetSize();


  }

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_LEAF_PAGE_TYPE::RemoveAndDeleteRecord(const KeyType &key,
                                                        const KeyComparator &comparator) -> int {
  // TODO(student): Remove a key-value pair
  // Find key
  int p =KeyIndex(key, comparator);
  if (p>= GetSize()|| comparator(key, array_[p].first)|| comparator( array_[p].first, key)){return GetSize();}
  int i = p;
  // Shift left
  while(i<GetSize()-1){
    array_[i] = array_[i+1];
    i += 1;
  }

  IncreaseSize(-1);
  return GetSize();
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_LEAF_PAGE_TYPE::MoveHalfTo(BPlusTreeLeafPage *recipient) {
  // TODO(student): Move second half of entries to recipient during split
  // Split half
  int s = GetSize()/2;
  int i = 0;
  // Move half
  while (i+s< GetSize()){
    recipient->array_[i] = array_[s+i];
    i += 1;
  }
  recipient->SetNextPageId(next_page_id_);
  recipient->SetSize(GetSize()-s);
  SetSize(s);
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_LEAF_PAGE_TYPE::MoveAllTo(BPlusTreeLeafPage *recipient) {
  // TODO(student): Move all entries to recipient during merge
  // Append all
  int i = 0;
  while (i< GetSize()){
    recipient->array_[recipient->GetSize()+ i] = array_[i];
    i += 1;
  }
  recipient->SetNextPageId(next_page_id_);
  recipient->IncreaseSize(GetSize());
  SetSize(0);
}


template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_LEAF_PAGE_TYPE::MoveFirstToEndOf(BPlusTreeLeafPage *recipient) {
  // TODO(student): Move first entry to end of recipient
  // Move first
  recipient->array_[recipient->GetSize()] = array_[0];
  recipient->IncreaseSize(1);
  
  int i = 0;
  // Shift left
  while (i< GetSize()-1){
    array_[i] = array_[i+1];
    i += 1;
  }
  IncreaseSize(-1);
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_LEAF_PAGE_TYPE::MoveLastToFrontOf(BPlusTreeLeafPage *recipient) {
  // TODO(student): Move last entry to front of recipient
  // Shift right
  int i = recipient->GetSize();
  while (i >0){
    recipient->array_[i] = recipient->array_[i-1];
    i -= 1;
  }
  // Move last
  recipient->array_[0] = recipient->array_[GetSize()-1];
  recipient->IncreaseSize(1);
  IncreaseSize(-1);
}

template class BPlusTreeLeafPage<int, RID, std::less<int>>;

}  // namespace onebase
