#pragma once

/**
 * Performs compile time AND check to all the types specified in the packed parameter,
 * short-circuits when the first `false` Type::Value is reached, TAnd::Value will be true if all
 * Type::Value in Types are true
 * @tparam Types A packed typed parameter, expected to be objects with a static field ::Value
 */
template<class... Types>
struct TAnd;

template<bool BoolValue, class... Types>
struct TAndValue
{
	constexpr static bool Value = TAnd<Types...>::Value;
};

template <class... Types>
struct TAndValue<false, Types...>
{
	constexpr static bool Value = false;
};

template<class FirstType, class... NextTypes>
struct TAnd<FirstType, NextTypes...> : TAndValue<FirstType::Value, NextTypes...>
{

};

template<>
struct TAnd<>
{
	static constexpr bool Value = true;
};

/**
 * Performs compile time OR check to all the types specified in the packed parameter,
 * short-circuits when the first `true` Type::Value is reached, TOr::Value will be true if at least one of the
 * Type::Value in Types is true
 * @tparam Types A packed typed parameter, expected to be objects with a static field ::Value
 */
template<class... Types>
struct TOr;

template<bool BoolValue, class... Types>
struct TOrValue
{
	constexpr static bool Value = TOr<Types...>::Value;
};

template<class... Types>
struct TOrValue<true, Types...>
{
	constexpr static bool Value = true;
};

template<class FirstType, class... NextTypes>
struct TOr<FirstType, NextTypes...> : TOrValue<FirstType::Value, NextTypes...>
{

};

template<>
struct TOr<>
{
	constexpr static bool Value = false;
};


/**
 * Performs compile time OR check to all the types specified in the packed parameter,
 * short-circuits when the first `true` Type::Value is reached, TOr::Value will be true if at least one of the
 * Type::Value in Types is true
 * @tparam Types A packed typed parameter, expected to be objects with a static field ::Value
 */


template<bool BoolValue>
struct TNotValue
{
	constexpr static bool Value = false;
};

template<>
struct TNotValue<false>
{
	constexpr static bool Value = true;
};

template<class Type>
struct TNot : TNotValue<Type::Value>
{

};

// template template parameter T has a parameter list, which
// consists of one type template parameter with a default
template<template<typename A = float> typename T>
struct A
{
	void f();
	void g();
};