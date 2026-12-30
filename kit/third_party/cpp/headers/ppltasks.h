// Our own, for building the C++ library.
#pragma once
// Only the names that <future> speaks of. std::async needs Microsoft's Concurrency Runtime, which is not here.
namespace Concurrency { template <class T> class task { public: void wait(); }; template <class F> task<void> create_task(F); }
