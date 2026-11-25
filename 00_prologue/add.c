int add(int a, int b) {
  return a + b;
}

[[clang::optnone]] int main(int arg_count, char **args) {
  [[clang::noinline]] return add(1234, 5678);
}
