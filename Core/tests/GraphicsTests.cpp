#include "Test.h"

#include "forge/Graphics.h"

using namespace forge;

TEST_CASE("Ajustes gráficos: cada calidad apaga primero lo que más consume") {
    const auto order = graphicsByCost();
    for (std::size_t i = 1; i < order.size(); ++i) CHECK(graphicsInfo(order[i - 1]).costMs >= graphicsInfo(order[i]).costMs);
    const GraphicsConfig cfg;
    for (int i = 0; i < kGraphicsElements; ++i) {
        const GraphicsElement e = order[static_cast<std::size_t>(i)];
        CHECK(GraphicsChoice::preset(GraphicsLevel::High, cfg).on(e));
        CHECK(GraphicsChoice::preset(GraphicsLevel::Medium, cfg).on(e) == (i >= cfg.mediumOff));
        CHECK(GraphicsChoice::preset(GraphicsLevel::Low, cfg).on(e) == (i >= cfg.lowOff));
    }
    CHECK(cfg.lowOff > cfg.mediumOff && cfg.mediumOff > 0);
}

TEST_CASE("Ajustes gráficos: tocar un elemento pasa a personalizada y devolverlo vuelve a la calidad") {
    GraphicsChoice c = GraphicsChoice::preset(GraphicsLevel::Medium);
    CHECK(c.level() == GraphicsLevel::Medium);
    c.set(GraphicsElement::RimLight, false);
    CHECK(c.level() == GraphicsLevel::Custom && c.base() == GraphicsLevel::Medium);
    c.set(GraphicsElement::RimLight, true);
    CHECK(c.level() == GraphicsLevel::Medium);
}

TEST_CASE("Ajustes gráficos: se guardan y se recuperan, y un texto roto no rompe nada") {
    GraphicsChoice c = GraphicsChoice::preset(GraphicsLevel::Low);
    c.set(GraphicsElement::Occlusion, true);
    const GraphicsChoice back = GraphicsChoice::fromText(c.toText());
    CHECK(back.toText() == c.toText() && back.base() == GraphicsLevel::Low);
    CHECK(GraphicsChoice::fromText("").level() == GraphicsLevel::High);
    CHECK(GraphicsChoice::fromText("base=rara;;=;lumen;lumen=x;sombras=0").level() == GraphicsLevel::Custom);
    CHECK(!GraphicsChoice::fromText("sombras=0").on(GraphicsElement::SoftShadows));
    CHECK(GraphicsChoice::fromText("sombras=0").on(GraphicsElement::Relief));
}
