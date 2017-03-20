# Header-only progress bar for C++

## Requirements
Linux

C++14 compliant compiler


## Usage
Simply include `<cpg/cpg.hpp>`

The interface is based on https://pypi.python.org/pypi/tqdm

### Basic interfaces:
#### Range interface
```c++
#include <cpg/cpg.hpp>

std::vector<int> v = {0, 1, 2, 3};

// range based interface
for (auto i : cpg::cpg(v))

// iterator based interface
for (auto i : cpg::cpg(v.begin(), v.end())

// also works with integers
for (auto i : cpg::cpg(0, 4))

// identical
for (auto i : cpg::cpg(4))
```

#### Manual interface
```c++
#include <cpg/cpg.hpp>

// known total size
cpg::cpg_cfg cfg;
cfg.total = 1000;
auto progress = cpg::cpg(cfg);

for(auto i = 0; i < 100; i+=10){
    progress.update(10);
}


// unknown total size, displays less information
auto progress2 = cpg::cpg();
for(auto i = 0; i < 100; i+=10){
    progress.update(10);
}
```


