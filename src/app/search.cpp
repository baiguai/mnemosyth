#include "search.hpp"

#include <cctype>
#include <cstddef>

namespace mnemosyth::app
{
    /*>
        Search Helper Methods
    */
    namespace
    {
        /*!m
            Lowercase Text
        */
        std::string Lowercase(const std::string& text)
        {
            std::string result;
            result.reserve(text.size());

            for (unsigned char ch : text)
            {
                result.push_back(static_cast<char>(std::tolower(ch)));
            }

            return result;
        }
        //!

        /*!m
            Wildcard Match
        */
        bool WildcardMatch(const std::string& text, const std::string& pattern)
        {
            std::size_t textIndex = 0;
            std::size_t patternIndex = 0;
            std::size_t starIndex = std::string::npos;
            std::size_t retryIndex = 0;

            while (textIndex < text.size())
            {
                if (patternIndex < pattern.size()
                    && pattern[patternIndex] == text[textIndex])
                {
                    ++textIndex;
                    ++patternIndex;
                }
                else if (patternIndex < pattern.size()
                         && pattern[patternIndex] == '*')
                {
                    starIndex = patternIndex++;
                    retryIndex = textIndex;
                }
                else if (starIndex != std::string::npos)
                {
                    patternIndex = starIndex + 1;
                    textIndex = ++retryIndex;
                }
                else
                {
                    return false;
                }
            }

            while (patternIndex < pattern.size()
                   && pattern[patternIndex] == '*')
            {
                ++patternIndex;
            }

            return patternIndex == pattern.size();
        }
        //!
    }
    //!

    /*!m
        Matches Search

        Matches case-insensitively. Queries without wildcards match as a
        substring; queries containing '*' match the whole value as a wildcard.
    */
    bool MatchesSearch(const std::string& text, const std::string& query)
    {
        if (query.empty()) return true;

        const std::string haystack = Lowercase(text);
        const std::string needle = Lowercase(query);

        if (needle.find('*') == std::string::npos)
        {
            return haystack.find(needle) != std::string::npos;
        }

        return WildcardMatch(haystack, needle);
    }
    //!
}
