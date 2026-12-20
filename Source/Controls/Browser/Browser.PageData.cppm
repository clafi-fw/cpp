export module ClaFi.Browser.PageData;

import ClaFi.Browser.Consts;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Browser
{
    // Controls when a breadcrumb loads its child pages. See Browser
    export enum class ChildPageState
    {
        Unknown,    // The browser has no complete list of children.
        Expandable, // Open the menu even when the child list is empty.
        Cached      // Reuse the list until the page is refreshed.
    };

    export struct PageData;
    export using PageInitializer = std::function<void(PageData&)>;
    export using KeepPagePredicate = std::function<bool(const PageData&)>;

    export using PageDataPtr = std::unique_ptr<PageData>;
    export using PageDataList = std::vector<PageDataPtr>;

    // One node in the browser's page tree. See Browser
    export struct PageData
    {
    public:
        PageData(PageData* parent, std::wstring_view name);
        // Always appends a new page, even if the name already exists.
        PageData& appendChild(std::wstring_view childName, const PageInitializer& initialize);
        // Appends one child per path segment and returns the last page.
        PageData& appendChildPath(std::wstring_view path, const PageInitializer& initialize);
        std::size_t depth(); // The root has depth zero.
        // Returns the first page below the root, or the root itself when called on it.
        [[nodiscard]] constexpr const PageData& topLevelPage() const;
        void writeText(Text&) const;
        std::wstring_view displayTitle() const;
        std::wstring path() const;
        // Creates missing pages if the first segment matches this page. See Browser#pagedata
        PageData* findOrCreatePath(std::wstring_view path, const PageInitializer& initialize);
        // Searches only direct children and returns nullptr on a miss.
        [[nodiscard]] PageData* findChild(std::wstring_view childName);
        // An expandable page can show a menu before any children are loaded.
        [[nodiscard]] bool hasChildMenu() const;
        // Returns children.size() for a page outside this list.
        [[nodiscard]] std::size_t childIndex(const PageData& child) const;
        // Ignores unknown children and indices outside the list.
        void moveChildTo(const PageData& child, std::size_t index);
        // Starting at index, removes each child rejected by keepPage. See Browser#pagedata
        void pruneChildrenFrom(std::size_t index, const KeepPagePredicate& keepPage);
        // Preserves the page address and clears the title derived from the old name.
        void rename(std::wstring_view newName);
    public:
        PageData* parent{};
        std::wstring name;
        std::wstring title{};
        ChildPageState childPageState{};
        PageDataList children{};
    };

    PageData::PageData(PageData* parent, std::wstring_view name)
        :
        parent{ parent },
        name{ name }
    {
    }

    PageData& PageData::appendChild(std::wstring_view childName, const PageInitializer& initialize)
    {
        children.push_back(std::make_unique<PageData>(this, childName));
        PageData& child = *children.back();
        initialize(child);
        return child;
    }

    PageData& PageData::appendChildPath(std::wstring_view path, const PageInitializer& initialize)
    {
        std::size_t separator = path.find(ConfigNames::PathSeparator);
        if (separator == path.npos)
            return appendChild(path, initialize);
        const std::wstring_view childName = path.substr(0, separator);
        PageData& newChild = appendChild(childName, initialize);
        const std::wstring_view remainingPath = path.substr(separator + 1ull);
        return newChild.appendChildPath(remainingPath, initialize);
    }

    std::size_t PageData::depth()
    {
        return parent ? parent->depth() + 1ull : 0;
    }

    constexpr const PageData& PageData::topLevelPage() const
    {
        const PageData* page = this;
        while (page->parent && page->parent->parent)
            page = page->parent;
        return *page;
    }

    void PageData::writeText(Text& text) const
    {
        text << displayTitle();
    }

    std::wstring_view PageData::displayTitle() const
    {
        return title.empty() ? (name.empty() ? ConfigNames::UntitledPage : name) : title;
    }

    std::wstring PageData::path() const
    {
        std::wstring result{};
        if (parent)
        {
            result = parent->path();
            result.append(L"/");
        }
        result.append(name);
        return result;
    }

    PageData* PageData::findOrCreatePath(std::wstring_view path, const PageInitializer& initialize)
    {
        std::size_t separator = path.find(ConfigNames::PathSeparator, 0);
        if (separator == path.npos)
        {
            if (name == path)
                return this;
        }
        else
            if (name == path.substr(0ull, separator))
            {
                const std::wstring_view remainingPath = path.substr(separator + 1ull);
                for (PageDataPtr& child : children)
                    if (PageData* page = child->findOrCreatePath(remainingPath, initialize))
                        return page;
                return &appendChildPath(remainingPath, initialize);
            }
        return nullptr;
    }

    PageData* PageData::findChild(const std::wstring_view childName)
    {
        for (const PageDataPtr& child : children)
            if (child->name == childName)
                return child.get();

        return nullptr;
    }

    bool PageData::hasChildMenu() const
    {
        return !children.empty() || childPageState == ChildPageState::Expandable;
    }

    std::size_t PageData::childIndex(const PageData& child) const
    {
        for (std::size_t i = 0; i != children.size(); ++i)
            if (children[i].get() == &child)
                return i;

        return children.size();
    }

    void PageData::moveChildTo(const PageData& child, const std::size_t index)
    {
        if (index >= children.size())
            return;

        const std::size_t currentIndex = childIndex(child);
        if (currentIndex == children.size())
        {
            return;
        }

        const PageDataList::iterator found = children.begin() + currentIndex;

        // Tabs keep pointers to the pages while their owning pointers move.
        moveToPosition(found, children.begin() + index);
    }

    void PageData::pruneChildrenFrom(const std::size_t index, const KeepPagePredicate& keepPage)
    {
        if (index >= children.size())
            return;

        const PageDataList::iterator first = children.begin() + index;
        children.erase(
            std::remove_if(first, children.end(), [&keepPage](const PageDataPtr& child){
                return !keepPage(*child);
            }),
            children.end()
        );
    }

    void PageData::rename(const std::wstring_view newName)
    {
        name = newName;
        title.clear();
    }
}
