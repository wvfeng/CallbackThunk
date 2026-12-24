#pragma once

#include <callback_thunk/callback.hpp>

// Source compatibility with the original Delegate<Return, Args...> API.
template<class Return, class... Args>
using Delegate = callback_thunk::Callback<Return(Args...)>;
