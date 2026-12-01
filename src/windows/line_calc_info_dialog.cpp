#include "line_calc_info_dialog.h"

#include <string>
#include <utility>

#include "res/linberakning_excel.h"

// Byter dokumentet som visas. Titeln och texten sparas och läggs in i onLoad, så att anropet
// går att göra före run(owner).
void LineCalcInfoDialog::setDocument(std::string title, std::string_view markdown)
{
    title_ = std::move(title);
    markdown_ = std::string(markdown);
    custom_ = true;
}

// Startlogik, körs när fönstret laddas (aldrig i konstruktorn). Utan setDocument kommer texten ur
// res/linberakning_excel.md, som CMake bygger in som kLineCalcExcelMd.
void LineCalcInfoDialog::onLoad(glaze::Widget*, glaze::EventArgs&)
{
    if (custom_) {
        setTitle(title_);
        docView.setText(markdown_);
        return;
    }
    docView.setText(std::string(kalkyl::res::kLineCalcExcelMd));
}
