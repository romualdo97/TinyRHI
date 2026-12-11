#include "Logging/Log.h"
#include <cassert>
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FUtf8String LexToString(const ELogVerbosity Verbosity)
{
    switch (Verbosity)
    {
        case ELogVerbosity::NoLogging:
            return FUtf8String("NoLogging");
        case ELogVerbosity::Error:
            return FUtf8String("Error");
        case ELogVerbosity::Log:
            return FUtf8String("Log");
        case ELogVerbosity::Verbose:
            return FUtf8String("Verbose");
        case ELogVerbosity::Num:
		default:
			return FUtf8String("Unknown");
	}
}

ELogVerbosity StringToLex(const FUtf8String& Verbosity)
{
    if (Verbosity.GetString() == "NoLogging")
    {
        return ELogVerbosity::NoLogging;
    }

    if (Verbosity.GetString() == "Error")
    {
        return ELogVerbosity::Error;
    }

    if (Verbosity.GetString() == "Log")
    {
        return ELogVerbosity::Log;
    }

    if (Verbosity.GetString() == "Verbose")
    {
        return ELogVerbosity::Verbose;
    }

    assert(false);
	return ELogVerbosity::Fatal; // Unreachable, added to handle warning C4715: 'StringToLex': not all control paths return a value in MSVC
}

bool FLogger::bIsEnabled = false;
std::unordered_map<FLogCategoryId, FLogCategory> FLogger::LogCategories;

void FLogger::Initialize()
{
    bIsEnabled = FParse::Value(FCommandLine::Get(), FUtf8String{"-Log"});

    FUtf8String LogCmds;
    FParse::Value(FCommandLine::Get(), FUtf8String{"-LogCmds"}, LogCmds);

    std::vector<FUtf8String> CategoriesVerbosity = LogCmds.Split(FUtf8String{","});
    for (const FUtf8String& CategoryVerbosityRaw : CategoriesVerbosity)
    {
        // Remove empty space after comma CategoryA ValueA, CategoryB ValueB
        std::string CategoryCmd = CategoryVerbosityRaw.GetString();
        if (CategoryCmd[0] == ' ')
        {
            CategoryCmd.erase(0, 1);
        }

        std::vector<FUtf8String> Pair = FUtf8String{std::move(CategoryCmd)}.Split(FUtf8String{" "});
        if (Pair.size() != 2)
        {
            continue;
        }

        FLogCategoryId CategoryId = GetCategory(Pair[0]);
        if (!CategoryId)
        {
            continue;
        }

        LogCategories[CategoryId].Verbosity = StringToLex(Pair[1]);
    }
}

FLogCategoryId FLogger::GetCategory(const FUtf8String& CategoryName)
{
    static FLogCategoryId IdGenerator;

    if (CategoryName.Len() == 0)
    {
        assert(false);
    }

    // Returns an existing handle
    for (const std::pair<const FLogCategoryId, FLogCategory>& CategoryEntry : LogCategories)
    {
        if (CategoryEntry.second.Name.GetString() == CategoryName.GetString())
        {
            return CategoryEntry.first;
        }
    }

    // Create a new category
    ++IdGenerator;
    LogCategories[IdGenerator] = FLogCategory{CategoryName, IdGenerator };
    return IdGenerator;
}

const char* FLogger::GetCategoryName(FLogCategoryId CategoryId)
{
    return LogCategories[CategoryId].Name.GetString().c_str();
}

bool FLogger::CanPrint(const FLogCategoryId CategoryId, const ELogVerbosity Verbosity)
{
	const auto FoundIterator = LogCategories.find(CategoryId);
	if (FoundIterator == LogCategories.end())
	{
		return false; // Category not found
	}

	if (Verbosity == ELogVerbosity::Fatal || Verbosity == ELogVerbosity::Error)
	{
		return true;
	}

    if (!bIsEnabled)
    {
        return false;
    }

    if (Verbosity == ELogVerbosity::NoLogging || FoundIterator->second.Verbosity == ELogVerbosity::NoLogging)
    {
        return false;
    }

    return Verbosity <= FoundIterator->second.Verbosity;
}
