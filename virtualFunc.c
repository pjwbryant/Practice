#include <stdio.h>

/* ==========================================
 * 1. 定义虚函数表 (VTable)
 * ========================================== */
// 声明函数指针类型，void* 相当于 C++ 中的 this 指针
typedef void (*SpeakFunc)(void*);  

struct AnimalVTable {
    SpeakFunc speak; // 如果有更多虚函数，就继续往下加
};

/* ==========================================
 * 2. 定义基类 (Base Class)
 * ========================================== */
struct Animal {
    const struct AnimalVTable* vptr; // 虚指针：必须放在结构体第一个位置
    int age;                         // 成员变量
};

/* ==========================================
 * 3. 定义派生类 (Derived Classes)
 * ========================================== */
struct Dog {
    struct Animal base; // 模拟继承：基类必须是第一个成员，保证内存布局兼容
    int bone_count;     // Dog 特有的变量
};

struct Cat {
    struct Animal base;
    int mouse_count;
};

/* ==========================================
 * 4. 实现类的方法 (Methods)
 * ========================================== */
void Animal_speak(void* this_ptr) {
    printf("Animal makes a sound.\n");
}

void Dog_speak(void* this_ptr) {
    // 将 void* 强转回真实的类型
    struct Dog* dog = (struct Dog*)this_ptr;
    printf("Dog barks! (Age: %d)\n", dog->base.age);
}

void Cat_speak(void* this_ptr) {
    printf("Cat meows!\n");
}

/* ==========================================
 * 5. 每个类的虚函数表
 * ========================================== */
const struct AnimalVTable animal_vtable = { Animal_speak };
const struct AnimalVTable dog_vtable    = { Dog_speak };
const struct AnimalVTable cat_vtable    = { Cat_speak };

/* ==========================================
 * 6. 构造函数 (Constructors) - 负责绑定 vptr
 * ========================================== */
void Animal_init(struct Animal* animal, int age) {
    animal->vptr = &animal_vtable; // 绑定基类虚表
    animal->age = age;
}

void Dog_init(struct Dog* dog, int age) {
    dog->base.age = age;
    // 多态的灵魂：在派生类构造时，覆盖 vptr 指向派生类的虚表
    dog->base.vptr = &dog_vtable; 
    dog->bone_count = 10;
}

void Cat_init(struct Cat* cat, int age) {
    cat->base.age = age;
    cat->base.vptr = &cat_vtable; // 指向 Cat 的虚表
}

/* ==========================================
 * 7. 模拟 C++ 的多态调用机制 (动态决议)
 * ========================================== */
// 接收基类指针，但能调用实际子类的行为
void play_sound(struct Animal* animal) {
    // 编译器遇到 `animal->speak()` 时，翻译成下面这样：
    // 对象 -> 找虚指针 -> 找虚表对应的函数地址 -> 执行函数(传入 this 指针)
    animal->vptr->speak(animal); 
}

/* ==========================================
 * 8. 测试 Main 函数
 * ========================================== */
int main() {
    // 1. 初始化对象
    struct Dog myDog;
    Dog_init(&myDog, 3);

    struct Cat myCat;
    Cat_init(&myCat, 2);

    // 2. 向上转型 (Upcasting) : 将 Dog/Cat 指针转换为 Animal 指针
    // 因为基类在第一位，强转地址是不变的，非常安全
    struct Animal* ptr1 = (struct Animal*)&myDog;
    struct Animal* ptr2 = (struct Animal*)&myCat;

    // 3. 触发多态！
    // 传进去的都是 Animal*，但表现出了不同的行为
    play_sound(ptr1); // 输出: Dog barks! (Age: 3)
    play_sound(ptr2); // 输出: Cat meows!

    return 0;
}