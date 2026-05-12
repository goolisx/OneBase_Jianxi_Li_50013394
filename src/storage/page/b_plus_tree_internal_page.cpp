#include "onebase/storage/page/b_plus_tree_internal_page.h"
#include <functional>
#include "onebase/common/exception.h"

namespace onebase {

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::Init(int max_size) {
  SetPageType(IndexPageType::INTERNAL_PAGE);
  SetMaxSize(max_size);
  SetSize(0);
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::KeyAt(int index) const -> KeyType {
  return array_[index].first;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::SetKeyAt(int index, const KeyType &key) {
  array_[index].first = key;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::ValueAt(int index) const -> ValueType {
  return array_[index].second;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::SetValueAt(int index, const ValueType &value) {
  array_[index].second = value;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::ValueIndex(const ValueType &value) const -> int {
  // TODO(student): Find the index of the given value in the internal page
  // Find child
  int i = 0;
  while (i<GetSize()){
    if (array_[i].second == value){return i;}
    i += 1;
  }
  return -1;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::Lookup(const KeyType &key, const KeyComparator &comparator) const -> ValueType {
  // TODO(student): Find the child page that should contain the given key
  // Pick child
  int i = GetSize() - 1;
  while (i>0){
    if (!comparator(key,array_[i].first)){return array_[i].second;}
    i -= 1;
  }
  return array_[0].second;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::PopulateNewRoot(const ValueType &old_value, const KeyType &key,
                                                      const ValueType &new_value) {
  // TODO(student): Create a new root with one key and two children
  // New root
  array_[0].second = old_value;
  array_[1] = {key,new_value};
  SetSize(2);
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::InsertNodeAfter(const ValueType &old_value, const KeyType &key,
                                                      const ValueType &new_value) -> int {
  // TODO(student): Insert a new key-value pair after old_value
  // Find old
  int id = ValueIndex(old_value);
  int i = GetSize() - 1;
  // Shift right
  while (i>id){ 
    array_[i+1] = array_[i];
    i -= 1;
  }
  // Add entry
  array_[id+1] = {key,new_value};
  IncreaseSize(1);
  return GetSize();

}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::Remove(int index) {
  // TODO(student): Remove the key-value pair at the given index
  // Shift left
  int i = index;
  while (i< GetSize()-1){ 
    array_[i] = array_[i+1];
    i += 1;
  }

  IncreaseSize(-1);

}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::RemoveAndReturnOnlyChild() -> ValueType {
  // TODO(student): Remove all entries and return the only remaining child
  // Only child
  ValueType cd= array_[0].second;
  SetSize(0);
  return cd;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::MoveAllTo(BPlusTreeInternalPage *recipient, const KeyType &middle_key) {
  // TODO(student): Move all entries to recipient during merge
  // Append all
  int b = recipient->GetSize();
  recipient->array_[b].first = middle_key;
  recipient->array_[b].second = array_[0].second;
  int i = 1;
  while (i < GetSize()){
    recipient->array_[b+i] = array_[i];
    i += 1;
  }
  recipient->IncreaseSize(GetSize());
  SetSize(0);
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::MoveHalfTo(BPlusTreeInternalPage *recipient, const KeyType &middle_key) {
  // TODO(student): Move the second half of entries to recipient during split
  // Split half
  int s = GetSize()/2;
  recipient->array_[0].first = middle_key;
  recipient->array_[0].second = array_[s].second;
  int i = 1;
  while(i+s < GetSize()){
    recipient->array_[i] = array_[i+s];
    i += 1;
  }
  recipient->SetSize(i);
  SetSize(s);
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::MoveFirstToEndOf(BPlusTreeInternalPage *recipient, const KeyType &middle_key) {
  // TODO(student): Move first entry to end of recipient (redistribute)
  // Move first
  recipient->array_[recipient->GetSize()].first = middle_key;
  recipient->array_[recipient->GetSize()].second = array_[0].second;
  recipient->IncreaseSize(1);
  int i= 0;
  // Shift left
  while(i<GetSize()-1){
    array_[i] = array_[i+1];
    i += 1;
  }
  IncreaseSize(-1);
}

template <typename KeyType, typename ValueType, typename KeyComparator>
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::MoveLastToFrontOf(BPlusTreeInternalPage *recipient, const KeyType &middle_key) {
  // TODO(student): Move last entry to front of recipient (redistribute)
  // Shift right
  int i = recipient->GetSize();
  while (i>0){
    recipient->array_[i] = recipient->array_[i-1];
    i -= 1;
  }
  // Move last
  recipient->array_[0].second = array_[GetSize()-1].second;
  recipient->array_[1].first = middle_key;
  recipient->IncreaseSize(1);
  IncreaseSize(-1);
  
}

template class BPlusTreeInternalPage<int, page_id_t, std::less<int>>;

}  // namespace onebase
