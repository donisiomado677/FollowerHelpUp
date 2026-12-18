#include "game/OwnIds.h"

namespace fhu::game
{

bool GiveOurId(RE::TESForm *form, IdRange &range)
{
    if (!form)
        return false;
    if (range.next == 0)
        range.next = range.first;
    auto *save = RE::BGSSaveLoadGame::GetSingleton();
    while (range.next <= range.last &&
           (RE::TESForm::LookupByID(range.next) || (save && save->IsFormIDInUse(range.next))))
        ++range.next;
    if (range.next > range.last)
        return false;
    const RE::FormID id = range.next++;
    form->SetFormID(id, false);
    return form->GetFormID() == id && RE::TESForm::LookupByID(id) == form;
}

} // namespace fhu::game
