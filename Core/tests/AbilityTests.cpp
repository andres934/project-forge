#include "Test.h"

#include "forge/Abilities.h"

#include <cmath>
#include <set>

using namespace forge;

TEST_CASE("El catalogo tiene las 14 habilidades de cada arma de 1.6.1") {
    for (WeaponFamily f : {WeaponFamily::Gauntlets, WeaponFamily::Sword}) {
        const auto list = abilitiesOf(f);
        CHECK(list.size() == 14);
        int core = 0, active = 0, passive = 0, ultimate = 0;
        for (const AbilityDef* d : list) {
            if (d->kind == AbilityKind::Core) ++core;
            if (d->kind == AbilityKind::Active) ++active;
            if (d->kind == AbilityKind::Passive) ++passive;
            if (d->kind == AbilityKind::Ultimate) ++ultimate;
        }
        CHECK(core == 4);
        CHECK(active == 4);
        CHECK(passive == 5);
        CHECK(ultimate == 1);
        CHECK(ultimateOf(f) != nullptr);
        CHECK(ultimateOf(f)->unlockLevel == 30);
    }
    std::set<std::string> ids;
    for (const AbilityDef& d : abilityCatalog()) ids.insert(d.id);
    CHECK(ids.size() == abilityCatalog().size());
}

TEST_CASE("Las nucleo de nivel 1 llegan solas y el resto se desbloquea por afinidad") {
    AbilityBook book;
    const AbilityDef* stab = findAbility("estocada");
    const AbilityDef* wave = findAbility("onda_de_filo");
    CHECK(book.rank(*stab, 1) == 1);
    CHECK(book.rank(*wave, 9) == 0);
    CHECK(book.rank(*wave, 10) == 1);
    CHECK(book.autoEquip(WeaponFamily::Sword, 1) == 2);  // Estocada y Tajo amplio
    CHECK(book.slot(WeaponFamily::Sword, 0)->id == "estocada");
    CHECK(book.slot(WeaponFamily::Sword, 1)->id == "tajo_amplio");
    CHECK(book.slot(WeaponFamily::Sword, 2) == nullptr);
    // Los guanteletes tienen sus propias ranuras
    CHECK(book.slot(WeaponFamily::Gauntlets, 0) == nullptr);
    CHECK(book.autoEquip(WeaponFamily::Gauntlets, 1) == 1);  // Avance relampago (el cargado va con el clic)
}

TEST_CASE("Solo se equipan activas y nucleo desbloqueadas, y sin repetir") {
    AbilityBook book;
    const int level = 30;
    CHECK(!book.equip(WeaponFamily::Sword, 0, *findAbility("versatilidad"), level));  // Pasiva
    CHECK(!book.equip(WeaponFamily::Sword, 0, *findAbility("juicio_del_filo"), level));  // Definitiva: tecla R
    CHECK(!book.equip(WeaponFamily::Sword, 0, *findAbility("corte_en_cruz"), level));  // Nivel 35
    CHECK(!book.equip(WeaponFamily::Sword, 0, *findAbility("embestida"), level));  // Otra arma
    CHECK(!book.equip(WeaponFamily::Sword, 4, *findAbility("remolino"), level));  // Solo 4 ranuras
    CHECK(book.equip(WeaponFamily::Sword, 0, *findAbility("remolino"), level));
    CHECK(book.equip(WeaponFamily::Sword, 2, *findAbility("remolino"), level));
    CHECK(book.slot(WeaponFamily::Sword, 0) == nullptr);  // Se movió, no se duplica
    CHECK(book.slot(WeaponFamily::Sword, 2)->id == "remolino");
}

TEST_CASE("Cada nivel de afinidad da un punto para subir rangos") {
    AbilityBook book;
    const AbilityDef& stab = *findAbility("estocada");
    CHECK(book.pointsTotal(1) == 0);
    CHECK(book.pointsTotal(99) == 98);
    CHECK(!book.raiseRank(stab, 1));
    CHECK(book.raiseRank(stab, 3));
    CHECK(book.raiseRank(stab, 3));
    CHECK(!book.raiseRank(stab, 3));  // Sin puntos
    CHECK(book.rank(stab, 3) == 3);
    CHECK(book.pointsAvailable(WeaponFamily::Sword, 3) == 0);
    CHECK(book.pointsAvailable(WeaponFamily::Gauntlets, 3) == 2);  // Los puntos son por familia
    book.resetPoints(WeaponFamily::Sword);
    CHECK(book.rank(stab, 3) == 1);
    CHECK(book.pointsAvailable(WeaponFamily::Sword, 3) == 2);
}

TEST_CASE("Las pasivas llegan a rango 3 como maximo") {
    AbilityBook book;
    const AbilityDef& v = *findAbility("versatilidad");
    for (int i = 0; i < 10; ++i) book.raiseRank(v, 99);
    CHECK(book.rank(v, 99) == 3);
}

TEST_CASE("El rango sube dano e impacto y acorta el enfriamiento") {
    const AbilityDef& d = *findAbility("tajo_amplio");
    const AttackAction r1 = rankedAction(d.action, 1);
    const AttackAction r5 = rankedAction(d.action, 5);
    CHECK(std::abs(r1.damageMultiplier - d.action.damageMultiplier) < 1e-9);
    CHECK(r5.damageMultiplier > r1.damageMultiplier);
    CHECK(r5.impact > r1.impact);
    CHECK(rankedCooldown(d, 10) < rankedCooldown(d, 1));
    CHECK(rankedCooldown(d, 10) >= d.cooldown * 0.7);
}

TEST_CASE("Las pasivas desbloqueadas suman sus efectos") {
    AbilityBook book;
    const PassiveModifiers low = book.passives(WeaponFamily::Sword, 5);
    CHECK(low.alternateDamage == 0);
    const PassiveModifiers high = book.passives(WeaponFamily::Sword, 50);
    CHECK(high.alternateDamage > 0);
    CHECK(high.parryWindow > 0);
    CHECK(high.blockStability > 0);
    CHECK(high.finisherBonus > 0);
    CHECK(high.momentumGain == 1);  // Respiración es de guanteletes
    const PassiveModifiers g = book.passives(WeaponFamily::Gauntlets, 50);
    CHECK(g.momentumGain > 1);
    CHECK(g.comboSpeed > 0);
    CHECK(g.dodgeCounterImpact > 1);
}

TEST_CASE("Los enfriamientos corren y se liberan") {
    Cooldowns cd;
    cd.start("estocada", 6);
    CHECK(!cd.ready("estocada"));
    cd.tick(5.9);
    CHECK(!cd.ready("estocada"));
    cd.tick(0.2);
    CHECK(cd.ready("estocada"));
    CHECK(cd.ready("otra"));
}

TEST_CASE("El impetu se llena, permite la definitiva y se vacia fuera de combate") {
    AbilityConfig cfg;
    Momentum m(cfg);
    CHECK(!m.consume());
    for (int i = 0; i < 40; ++i) m.add(cfg.momentumPerHit);
    CHECK(m.full());
    CHECK(m.value() == cfg.momentumMax);
    m.tick(10, 1);  // En combate no se vacía
    CHECK(m.full());
    m.tick(1, cfg.momentumDecayDelay + 1);
    CHECK(!m.full());
    m.set(cfg.momentumMax);
    CHECK(m.consume());
    CHECK(m.value() == 0);
}

TEST_CASE("Las habilidades tienen el comportamiento que piden en 1.6.1") {
    CHECK(findAbility("golpe_al_aire")->behavior == AbilityBehavior::Projectile);
    CHECK(findAbility("onda_de_filo")->projectile.pierce);
    CHECK(findAbility("rueda_de_torsion")->action.arcDegrees == 360);
    CHECK(findAbility("tajo_amplio")->action.arcDegrees > 0);
    CHECK(findAbility("rafaga")->behavior == AbilityBehavior::Channel);
    CHECK(findAbility("lectura")->stance.autoCounter);
    CHECK(!findAbility("hoja_vigilante")->stance.autoCounter);
    CHECK(findAbility("tajo_ascendente")->action.launch > 0);
    CHECK(findAbility("doble_palma")->action.knockback > 0);
    CHECK(findAbility("hacha_invertida")->action.launch > 0);
    CHECK(findAbility("mil_direcciones")->kind == AbilityKind::Ultimate);
    CHECK(findAbility("juicio_del_filo")->projectile.count > 1);
    // Ruptura: el golpe de pomo tiene mucho más impacto que daño
    CHECK(findAbility("golpe_de_pomo")->action.impact > findAbility("estocada")->action.impact * 2);
}

TEST_CASE("El remate de la rafaga alcanza a todo el que la rafaga estaba tocando") {
    const AbilityDef& d = *findAbility("rafaga");
    const AttackAction& end = d.channel.finisher;
    // Los puños barren hasta reach + radius; el remate se acerca desde ahí y golpea en área, no solo donde llega el puño.
    CHECK(end.gapClose >= d.action.reach + d.action.radius);
    CHECK(end.arcDegrees > 0);
    CHECK(end.arcDegrees < 180);  // Solo hacia delante
}

TEST_CASE("La rafaga se acelera golpe a golpe y solo remata si se mantiene hasta el final") {
    const ChannelSpec& spec = findAbility("rafaga")->channel;
    CHECK(isSlottable(*findAbility("rafaga")));
    const std::vector<double> times = channelHitTimes(spec);
    // Unos 29 golpes en 4 s (maqueta del 20 dic: 25 hasta la velocidad máxima), el primero a 0,28 s.
    CHECK(times.size() >= 22);
    CHECK(times.size() <= 32);
    CHECK(times.front() > 0.27);
    CHECK(times.front() < 0.29);
    CHECK(times.back() < spec.maxDuration);
    // Cada intervalo es igual o más corto que el anterior y nunca baja del mínimo.
    for (std::size_t i = 2; i < times.size(); ++i) {
        const double a = times[i - 1] - times[i - 2];
        const double b = times[i] - times[i - 1];
        CHECK(b <= a + 1e-9);
        CHECK(b >= spec.minInterval - 1e-9);
    }

    ChannelRun run(spec);
    int hits = 0;
    double cost = 0;
    double firstCost = run.staminaPerSecond();
    for (int i = 0; i < 4 * 60 + 5; ++i) {
        cost += run.staminaPerSecond() / 60.0;
        hits += run.tick(1.0 / 60.0);
    }
    CHECK(hits == static_cast<int>(times.size()));
    CHECK(run.reachedEnd());
    // Resistencia progresiva: al final cuesta mucho más por segundo que al empezar.
    CHECK(run.staminaPerSecond() > firstCost * 3);
    CHECK(cost > channelStaminaTotal(spec) * 0.9);
    CHECK(cost < channelStaminaTotal(spec) * 1.1);

    // Soltar antes: se acaba sin remate y no hay más golpes.
    ChannelRun early(spec);
    early.tick(1.0);
    early.release();
    CHECK(!early.active());
    CHECK(!early.reachedEnd());
    CHECK(early.tick(1.0) == 0);
}
