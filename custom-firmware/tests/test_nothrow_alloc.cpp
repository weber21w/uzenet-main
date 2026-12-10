#include <cassert>
#include <cstdlib>
#include <new>

static bool fail;
static std::size_t requested;
extern "C" void* __real_malloc(std::size_t);
extern "C" void* __wrap_malloc(std::size_t size) {
    requested=size;
    return fail ? nullptr : __real_malloc(size);
}
struct Item {
    static int live;
    Item() { ++live; }
    ~Item() { --live; }
    unsigned value=123;
};
int Item::live;
int main() {
    // Direct calls also exercise zero-size behavior without allocation elision.
    void* p=::operator new(0,std::nothrow);
    assert(p && requested==1);::operator delete(p);
    p=::operator new(137,std::nothrow);
    assert(p && requested==137);::operator delete(p);
    Item* item=new(std::nothrow) Item;
    assert(item && Item::live==1 && item->value==123);
    delete item;assert(Item::live==0);
    Item* items=new(std::nothrow) Item[5];
    assert(items && Item::live==5 && items[4].value==123);
    delete[] items;assert(Item::live==0);
    fail=true;
    assert(::operator new(0,std::nothrow)==nullptr);
    assert(::operator new(137,std::nothrow)==nullptr);
    assert(new(std::nothrow) Item==nullptr && Item::live==0);
    assert(new(std::nothrow) Item[5]==nullptr && Item::live==0);
    item=nullptr;items=nullptr;delete item;delete[] items;
    fail=false;
    item=new(std::nothrow) Item;
    assert(item && Item::live==1);delete item;assert(Item::live==0);
}
