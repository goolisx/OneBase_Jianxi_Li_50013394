#include "onebase/storage/index/b_plus_tree.h"
#include "onebase/storage/index/b_plus_tree_iterator.h"
#include <functional>
#include "onebase/common/exception.h"

namespace onebase {

template <typename KeyType, typename ValueType, typename KeyComparator>
BPLUSTREE_TYPE::BPlusTree(std::string name, BufferPoolManager *bpm, const KeyComparator &comparator,
                           int leaf_max_size, int internal_max_size)
    : Index(std::move(name)), bpm_(bpm), comparator_(comparator),
      leaf_max_size_(leaf_max_size), internal_max_size_(internal_max_size) {
  if (leaf_max_size_ == 0) {
    leaf_max_size_ = static_cast<int>(
        (ONEBASE_PAGE_SIZE - sizeof(BPlusTreePage) - sizeof(page_id_t)) /
        (sizeof(KeyType) + sizeof(ValueType)));
  }
  if (internal_max_size_ == 0) {
    internal_max_size_ = static_cast<int>(
        (ONEBASE_PAGE_SIZE - sizeof(BPlusTreePage)) /
        (sizeof(KeyType) + sizeof(page_id_t)));
  }
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto BPLUSTREE_TYPE::IsEmpty() const -> bool {
  return root_page_id_ == INVALID_PAGE_ID;
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto BPLUSTREE_TYPE::Insert(const KeyType &key, const ValueType &value) -> bool {
  // TODO(student): Insert a key-value pair into the B+ tree
  // 1. If tree is empty, create a new leaf root
  // 2. Find the leaf page for key
  // 3. Insert into leaf; if overflow, split and propagate up
  // New root
  if(IsEmpty()){
    page_id_t rid;
    auto *page = bpm_->NewPage(&rid);
    if(page==nullptr ){ return false;}
    auto *leaf = reinterpret_cast<LeafPage *>(page->GetData());
    
    leaf->Init(leaf_max_size_);
    leaf->SetParentPageId(INVALID_PAGE_ID);

    leaf->Insert(key, value, comparator_); 
    root_page_id_ = rid;
    bpm_->UnpinPage(rid, true);
    return true;
  }
  // Find leaf
  auto *leaf_page = bpm_->FetchPage(root_page_id_);
  auto *leaf_node = reinterpret_cast<BPlusTreePage *>(leaf_page->GetData());
  
  while(!leaf_node->IsLeafPage()){
    auto *in = reinterpret_cast<InternalPage *>(leaf_node);
    page_id_t cid = in->Lookup(key, comparator_);
    bpm_->UnpinPage(leaf_page->GetPageId(), false);
    leaf_page = bpm_->FetchPage(cid);
    leaf_node =reinterpret_cast<BPlusTreePage *>(leaf_page->GetData());
    }
  auto *leaf = reinterpret_cast<LeafPage *>(leaf_page->GetData());
  // Insert leaf
  int size = leaf->GetSize();
  int n_size = leaf->Insert(key, value, comparator_);
  if(n_size == size){
    bpm_->UnpinPage(leaf_page->GetPageId(), false);
    return false;
  }
  if (n_size<= leaf->GetMaxSize() ){
    bpm_->UnpinPage(leaf_page->GetPageId(), true);
    return true;
  }
  // Split leaf
  page_id_t n_leaf_id;
  auto *n_leaf_page = bpm_->NewPage(&n_leaf_id);
  auto *n_leaf = reinterpret_cast<LeafPage *>(n_leaf_page->GetData());
  
  n_leaf->Init(leaf_max_size_);
  n_leaf->SetParentPageId(leaf->GetParentPageId());
  leaf->MoveHalfTo(n_leaf);
  leaf->SetNextPageId(n_leaf_id);
  
  
  KeyType m_key = n_leaf->KeyAt(0);
  Page *o_cur = leaf_page;
  Page *n_cur= n_leaf_page;
  KeyType m_key_cur = m_key;

  // Push split
  while (true){
    auto *o_node = reinterpret_cast<BPlusTreePage *>(o_cur->GetData());
    auto *n_node = reinterpret_cast<BPlusTreePage *>(n_cur->GetData());
    // New root
    if( o_node->IsRootPage()){
      page_id_t n_rid;
      auto *n_rpage = bpm_->NewPage(&n_rid);
      auto *n_r = reinterpret_cast<InternalPage *>(n_rpage->GetData());
      n_r->Init(internal_max_size_);
      n_r->SetParentPageId(INVALID_PAGE_ID);
      n_r->PopulateNewRoot(o_cur->GetPageId(), m_key_cur, n_cur->GetPageId());
      o_node->SetParentPageId(n_rid);
      n_node->SetParentPageId(n_rid);
      root_page_id_ = n_rid;
      bpm_->UnpinPage(o_cur->GetPageId(), true);
      bpm_->UnpinPage(n_cur->GetPageId(), true);
      bpm_->UnpinPage(n_rid, true);
      break;
    }
    
    // Insert parent
    page_id_t pid = o_node->GetParentPageId();
    auto *ppage = bpm_->FetchPage(pid);
    auto *par = reinterpret_cast<InternalPage *>(ppage->GetData());
    
    n_node->SetParentPageId(pid);
    par->InsertNodeAfter(o_cur->GetPageId(), m_key_cur, n_cur->GetPageId());
    bpm_->UnpinPage(o_cur->GetPageId(), true);
    bpm_->UnpinPage(n_cur->GetPageId(), true);
    

    if(par->GetSize() <= par->GetMaxSize()){
      bpm_->UnpinPage(pid, true);
      break;
    }
    // Split parent
    KeyType m_key_p = par->KeyAt(par->GetSize()/2);
    page_id_t n_iid ;
    auto *n_ipage = bpm_->NewPage(&n_iid);
    auto *n_i = reinterpret_cast<InternalPage *>(n_ipage->GetData());
    n_i->Init(internal_max_size_);
    n_i->SetParentPageId(par->GetParentPageId());
    par->MoveHalfTo(n_i, m_key_p);
    
    int i=0;
    // Fix parent
    while (i< n_i->GetSize()){
      auto *cpage = bpm_->FetchPage(n_i->ValueAt(i));
      auto *chi  = reinterpret_cast<BPlusTreePage *>(cpage->GetData());
      chi->SetParentPageId(n_iid);
      bpm_->UnpinPage(cpage->GetPageId(), true);
      i += 1;
    }
    o_cur = ppage;
    n_cur = n_ipage;
    m_key_cur = m_key_p;
  }
  return true;

}

template <typename KeyType, typename ValueType, typename KeyComparator>
void BPLUSTREE_TYPE::Remove(const KeyType &key) {
  // TODO(student): Remove a key from the B+ tree
  // 1. Find the leaf page containing key
  // 2. Remove from leaf; if underflow, merge or redistribute
  if (IsEmpty()){return;}
  
  // Find leaf
  auto *page = bpm_->FetchPage(root_page_id_);
  auto *node = reinterpret_cast<BPlusTreePage *>(page->GetData());
  while(!node->IsLeafPage()){
    auto *in = reinterpret_cast<InternalPage *>(node);
    page_id_t cid = in->Lookup(key, comparator_);
    bpm_->UnpinPage(page->GetPageId(), false);
    page = bpm_->FetchPage(cid);
    node = reinterpret_cast<BPlusTreePage *>(page->GetData());
  }
  auto *leaf = reinterpret_cast<LeafPage *>(node);
  int os = leaf->GetSize();
  leaf->RemoveAndDeleteRecord(key, comparator_);
  if(os == leaf->GetSize()){
    bpm_->UnpinPage(page->GetPageId(), false);
    return;
  }
  page_id_t pid = page->GetPageId();
  if(node->IsRootPage()){
    if(leaf->GetSize() == 0){
      root_page_id_ = INVALID_PAGE_ID;
      bpm_->UnpinPage(pid, true);
      bpm_->DeletePage(pid);
      return;
    }
    bpm_->UnpinPage(pid, true);
    return;
  }
  if (leaf->GetSize() >= leaf->GetMinSize()){
    bpm_->UnpinPage(pid, true);
    return;
  }
  Page *cur = page;
  page_id_t cid = pid;
  auto *cnd = reinterpret_cast<BPlusTreePage *>(cur->GetData());
  while(true){
    page_id_t ppid = cnd->GetParentPageId();
    auto *ppg = bpm_->FetchPage(ppid);
    auto *par = reinterpret_cast<InternalPage *>(ppg->GetData());
    int idx = par->ValueIndex(cid);
    bool lft = idx > 0;
    page_id_t sid;
    if(lft){ sid = par->ValueAt(idx -1 );}
    else{sid =par->ValueAt(idx + 1); }
    
    auto *spg = bpm_->FetchPage(sid);
    auto *snd = reinterpret_cast<BPlusTreePage *>(spg->GetData());
    
    
    if(snd->GetSize() > snd->GetMinSize()){
      if(cnd->IsLeafPage()){
        auto *clf = reinterpret_cast<LeafPage *>(cnd);
        auto *slf = reinterpret_cast<LeafPage *>(snd);
        if(lft){
          slf->MoveLastToFrontOf(clf);
          par->SetKeyAt(idx, clf->KeyAt(0));
        } 
        else {
          
          slf->MoveFirstToEndOf(clf);
          par->SetKeyAt(idx + 1, slf->KeyAt(0));
        }
      } 
      else {
        auto *cin = reinterpret_cast<InternalPage *>(cnd);
        auto *sin = reinterpret_cast<InternalPage *>(snd);
        if(lft){
          KeyType nk = sin->KeyAt(sin->GetSize() - 1);
          sin->MoveLastToFrontOf(cin, par->KeyAt(idx));
          par->SetKeyAt(idx, nk);

          auto *cpg = bpm_->FetchPage(cin->ValueAt(0));
          auto *chn = reinterpret_cast<BPlusTreePage *>(cpg->GetData());
          chn->SetParentPageId(cid);
          bpm_->UnpinPage(cpg->GetPageId(), true);
        } 
        else {
          KeyType nk = sin->KeyAt(1);
          sin->MoveFirstToEndOf(cin, par->KeyAt(idx + 1));
          par->SetKeyAt(idx + 1, nk);
          
          auto *cpg = bpm_->FetchPage(cin->ValueAt(cin->GetSize() - 1));
          auto *chn = reinterpret_cast<BPlusTreePage *>(cpg->GetData());
          chn->SetParentPageId(cid);
          bpm_->UnpinPage(cpg->GetPageId(), true);
        }
      }

      bpm_->UnpinPage(sid, true);
      bpm_->UnpinPage(cid, true);
      bpm_->UnpinPage(ppid, true);
      return;
    }
    if(cnd->IsLeafPage()){
      auto *clf = reinterpret_cast<LeafPage *>(cnd);
      auto *slf = reinterpret_cast<LeafPage *>(snd);
      if(lft){
        clf->MoveAllTo(slf);
        par->Remove(idx);
        bpm_->UnpinPage(cid, true) ;
        bpm_->UnpinPage(sid, true);
        bpm_->DeletePage(cid);
      } else {

        slf->MoveAllTo(clf);
        par->Remove(idx + 1);
        bpm_->UnpinPage(sid, true);
        bpm_->UnpinPage(cid, true);
        bpm_->DeletePage(sid);
      }
    } 
    else {
      auto *cin = reinterpret_cast<InternalPage *>(cnd);
      auto *sin = reinterpret_cast<InternalPage *>(snd);
      if(lft){
        cin->MoveAllTo(sin, par->KeyAt(idx));
        int i = 0;
        while(i < sin->GetSize()){
          auto *cpg = bpm_->FetchPage(sin->ValueAt(i));
          auto *chn = reinterpret_cast<BPlusTreePage *>(cpg->GetData());
          chn->SetParentPageId(sid);
          bpm_->UnpinPage(cpg->GetPageId(), true);
          i += 1;
        }
        par->Remove(idx);
        bpm_->UnpinPage(cid, true);
        bpm_->UnpinPage(sid, true);
        bpm_->DeletePage(cid);
      } 
      else {
        sin->MoveAllTo(cin, par->KeyAt(idx + 1));
        int i = 0;
        while(i < cin->GetSize()){
          auto *cpg = bpm_->FetchPage(cin->ValueAt(i));
          auto *chn = reinterpret_cast<BPlusTreePage *>(cpg->GetData());
          chn->SetParentPageId(cid);
          bpm_->UnpinPage(cpg->GetPageId(), true);
          i += 1;
        }
        par->Remove(idx + 1);
        bpm_->UnpinPage(sid, true);
        bpm_->UnpinPage(cid, true);
        bpm_->DeletePage(sid);
      }
    }
    if(par->IsRootPage()){
      if(par->GetSize() == 1){
        
        page_id_t rid = par->RemoveAndReturnOnlyChild();
        root_page_id_ = rid;
        auto *rpg = bpm_->FetchPage(rid);
        auto *rnd = reinterpret_cast<BPlusTreePage *>(rpg->GetData());
        
        
        rnd->SetParentPageId(INVALID_PAGE_ID);
        bpm_->UnpinPage(rid, true);
        bpm_->UnpinPage(ppid, true);
        bpm_->DeletePage(ppid);
        return;
      }
      
      bpm_->UnpinPage(ppid, true);
      return;
    }
    if(par->GetSize() >= par->GetMinSize()){
      bpm_->UnpinPage(ppid, true);
      return;
    }
    
    cur = ppg;
    cid = ppid;
    cnd = reinterpret_cast<BPlusTreePage *>(cur->GetData());
  }
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto BPLUSTREE_TYPE::GetValue(const KeyType &key, std::vector<ValueType> *result) -> bool {
  // TODO(student): Search for key and add matching values to result
  if(IsEmpty()){return false;}
  // Find leaf
  auto *page = bpm_->FetchPage(root_page_id_);
  auto *node = reinterpret_cast<BPlusTreePage *>(page->GetData());
  while(!node->IsLeafPage()){
    auto *in = reinterpret_cast<InternalPage *>(page->GetData());
    page_id_t cid = in->Lookup(key, comparator_);
    bpm_->UnpinPage(page->GetPageId(), false);
    page = bpm_->FetchPage(cid);
    node = reinterpret_cast<BPlusTreePage *>(page->GetData());
  }
  
  // Lookup key
  auto *leaf = reinterpret_cast<LeafPage *>(node);
  ValueType val;
  bool found = leaf->Lookup(key, &val, comparator_);
  bpm_->UnpinPage(page->GetPageId(), false);
  if (found){ result->push_back(val);}
  return found;

}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto BPLUSTREE_TYPE::Begin() -> Iterator {
  // TODO(student): Return an iterator pointing to the first key
  if(IsEmpty()){return Iterator(INVALID_PAGE_ID, 0 , bpm_);}
  // Leftmost leaf
  auto *page = bpm_->FetchPage(root_page_id_);
  auto *node = reinterpret_cast<BPlusTreePage *>(page->GetData());


  while(!node->IsLeafPage()){
    auto *in = reinterpret_cast<InternalPage *>(page->GetData());
    page_id_t cid = in->ValueAt(0);
    bpm_->UnpinPage(page->GetPageId(), false);
    page = bpm_->FetchPage(cid);
    node = reinterpret_cast<BPlusTreePage *>(page->GetData());
  }
  
  page_id_t leaf_id = page->GetPageId();
  bpm_->UnpinPage(leaf_id, false);
  return Iterator(leaf_id, 0, bpm_);
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto BPLUSTREE_TYPE::Begin(const KeyType &key) -> Iterator {
  // TODO(student): Return an iterator pointing to the given key
  if(IsEmpty()){return Iterator(INVALID_PAGE_ID, 0 , bpm_);}
  // Find leaf
  auto *page = bpm_->FetchPage(root_page_id_);
  auto *node = reinterpret_cast<BPlusTreePage *>(page->GetData());


  while(!node->IsLeafPage()){
    auto *in = reinterpret_cast<InternalPage *>(page->GetData());
    page_id_t cid = in->Lookup(key, comparator_);
    bpm_->UnpinPage(page->GetPageId(), false);
    page = bpm_->FetchPage(cid);
    node = reinterpret_cast<BPlusTreePage *>(page->GetData());
  }
  

  auto *leaf = reinterpret_cast<LeafPage *>(node);
  // Find slot
  page_id_t leaf_id = page->GetPageId();
  int leaf_index = leaf->KeyIndex(key, comparator_);
  if(leaf_index >= leaf->GetSize()){
    leaf_id = leaf->GetNextPageId();
    leaf_index = 0;
  }
  bpm_->UnpinPage(page->GetPageId(), false);
  return Iterator(leaf_id, leaf_index, bpm_);
}

template <typename KeyType, typename ValueType, typename KeyComparator>
auto BPLUSTREE_TYPE::End() -> Iterator {
  return Iterator(INVALID_PAGE_ID, 0);
}

template class BPlusTree<int, RID, std::less<int>>;

}  // namespace onebase
