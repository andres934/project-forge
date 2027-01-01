// Personaje jugable del hito 2: cámara en tercera persona, correr, sprint, salto,
// esquiva según clase de peso, escalada libre con estamina y fijado de objetivo (GDD 2.3, 2.4, 2.9, 6.2).
// Todas las cifras vienen de DefaultGame.ini (Config=Game) para ajustarlas sin recompilar.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"

#include "forge/Abilities.h"
#include "forge/Attributes.h"
#include "forge/Combat.h"
#include "forge/Crafting.h"
#include "forge/Death.h"
#include "forge/Defense.h"
#include "forge/Dodge.h"
#include "forge/Drama.h"
#include "forge/DungeonRun.h"
#include "forge/LowReach.h"
#include "forge/Metrics.h"
#include "forge/Experience.h"
#include "forge/Feel.h"
#include "forge/Gathering.h"
#include "forge/Gear.h"
#include "forge/Inventory.h"
#include "forge/Save.h"
#include "forge/SmithQuest.h"
#include "forge/Stamina.h"
#include "forge/Trade.h"
#include "forge/Weapons.h"

#include "ForgeArmourVisual.h"
#include "ForgeGauntletVisual.h"
#include "ForgeCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;
class UAnimSequence;
class ATargetDummy;
class AForgeLootBag;
class AForgeInteractable;
class AForgeResourceNode;
class AForgeStation;
class AForgeSmith;
class AForgeCounter;
class AForgeBoss;
class AForgeDungeon;
class AForgeRift;
class USceneComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UPoseableMeshComponent;

// Menú lateral (Tab y K, 20 dic): no pausa el juego (13.5).
enum class EForgeMenuTab : uint8
{
	None,
	Inventory,
	Progress,
	Skills,
	Equipment,  // Lo que llevas puesto y combinar la espada (hito 10)
	Station,    // Recetas de la estación en la que estás
	Merchant,   // Comprar y vender (hito 11)
	Storage,    // Almacén del pueblo
	Smith       // Elegir la primera arma con el herrero (4.1)
};

UENUM(BlueprintType)
enum class EForgeMoveState : uint8
{
	Walking,
	Sprinting,
	Dodging,
	Climbing,
	Exhausted,
	Attacking,
	Blocking,
	Parrying,
	Staggered,
	Gathering,  // Talando, picando o procesando un tronco (hito 9)
	Crafting,   // Trabajando en una estación (hito 10)
	Stance,  // Postura de una habilidad (Hoja vigilante, Postura de flujo)
	Dead
};

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AForgeCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// ---- Lectura para el HUD ----
	EForgeMoveState GetMoveState() const { return MoveState; }
	const forge::Stamina& GetStamina() const { return StaminaModel; }
	const forge::Progression& GetProgression() const { return ProgressionModel; }
	double GetHealth() const { return Health; }
	double GetMaxHealth() const;
	AActor* GetLockedTarget() const { return LockedTarget.Get(); }
	bool IsInvulnerable() const { return InvulnerableTime > 0.f; }
	bool IsClimbableAhead() const { return bClimbableAhead; }
	forge::WeightClass GetWeightClass() const;
	FString GetMoveStateName() const;
	float GetChargeFraction() const;
	// Pose de carga (puñetazo cargado): animación y tiempo en ella (= fracción de carga) mientras se mantiene el botón.
	// Devuelve false si ahora no toca mostrarla. La aplica UForgeAnimInstance encima de la locomoción.
	bool GetChargePose(UAnimSequence*& OutAnim, float& OutTime) const;
	// Deslizándose o frenando a ras de suelo, con suelo bajo los pies: hacia dónde mira ese suelo.
	bool IsSlidePose(FVector& OutFloorNormal) const;
	// Bloqueando con guanteletes: los brazos se apartan de lo que ocupe la cabeza con lo que lleve puesto.
	bool IsGuardPose() const { return MoveState == EForgeMoveState::Blocking && ActiveFamily == forge::WeaponFamily::Gauntlets && DrinkLeft <= 0.f; }
	const TSharedPtr<const forge::HeadShape>& GetHeadShape() const { return ArmourVisual.GetHead(); }
	double GetBracerThickness() const { return ArmourVisual.GetBracer(); }
	bool IsPanelVisible() const { return bPanelVisible; }
	AActor* GetLastHitTarget() const { return LastHitTarget.Get(); }
	const forge::MetricsLog& GetMetrics() const { return Metrics; }
	double GetMeleeDamage() const;
	const forge::DefenseState& GetDefense() const { return Defense; }
	float GetStaggerTimeLeft() const { return StaggerTimeLeft; }

	// Golpe de un enemigo o muñeco (hitos 4 y 5): el núcleo decide bloqueo, parry, esquiva o golpe recibido.
	// HitSound: lo que se oye si te alcanza (mordisco, corte…), encima de tu golpe recibido.
	void ReceiveEnemyAttack(const forge::IncomingAttack& Attack, AActor* From, const std::string& HitSound = std::string());
	// Un enemigo ha caído: su botín (según el equipo que llevaba, hito 8) va a lo recogido en la salida.
	void OnEnemyKilled(AActor* Enemy, const TArray<TPair<FString, int32>>& Loot);

	// ---- Muerte y bolsa recuperable (hito 5, GDD 2.6) ----
	bool IsDead() const { return MoveState == EForgeMoveState::Dead; }
	float GetDeathTimeLeft() const { return DeathTimeLeft; }
	const TArray<FString>& GetDeathSummary() const { return DeathSummary; }
	const forge::Expedition& GetExpedition() const { return Expedition; }
	AForgeLootBag* GetBagActor() const { return BagActor.Get(); }
	bool IsNearBag() const;
	// Lo que se usaría ahora con E (puertas y demás), el más cercano a su alcance; nullptr si no hay.
	AForgeInteractable* FindInteractable() const;
	float GetExitHoldFraction() const;
	FVector GetSafePoint() const { return SafePoint; }
	bool IsInSafeZone() const;

	FString GetCurrentAttackName() const { return MoveState == EForgeMoveState::Attacking ? FString(UTF8_TO_TCHAR(CurrentAttack.name.c_str())) : FString(); }

	// ---- Recolección (hito 9, ForgeCharacterGathering.cpp) ----
	bool StartGather(AForgeResourceNode* Node);
	bool IsGathering() const { return MoveState == EForgeMoveState::Gathering; }
	bool IsProcessingTrunk() const { return bGatherProcessing; }
	const forge::GatherRun& GetGatherRun() const { return GatherRunState; }
	float GetGatherProgress() const;
	// Destello del último intento de precisión: 0 si ya pasó; bOutHit dice si acertó.
	float GetGatherFlash(bool& bOutHit) const { bOutHit = bGatherFlashHit; return GatherFlashLeft; }
	// Aviso de la tecla E: qué se hace con el recurso o qué falta para poder.
	FString DescribeGather(const AForgeResourceNode& Node) const;
	FString GetToolSummary() const;
	const forge::ToolBelt& GetTools() const { return GatherTools; }
	void ShowWorldNotice(const FVector& Location, const FString& Text, const FLinearColor& Color, float Scale) { ShowFloatingText(Location, Text, Color, Scale); }

	// ---- Fabricación y equipo (hito 10, ForgeCharacterCrafting.cpp) ----
	bool IsCrafting() const { return MoveState == EForgeMoveState::Crafting; }
	const forge::CraftRun& GetCraftRun() const { return CraftRunState; }
	FString GetCraftTitle() const;
	void OpenStation(AForgeStation* Station);
	AForgeStation* GetStation() const;
	bool UiStartCraft(const forge::RecipeDef& Recipe, int32 Units, const std::string& Supplement);
	bool UiEquip(int32 Uid);
	bool UiUnequip(forge::GearSlot Slot);  // Quitarse la pieza sin poner otra
	const forge::GearBag& GetGear() const { return Gear; }
	const forge::Loadout& GetLoadout() const { return Equipped; }
	const forge::LoadoutStats& GetEquipStats() const { return EquipStats; }
	const forge::CraftLog& GetCraftLog() const { return CraftTotals; }
	forge::CraftingConfig GetCraftingConfig() const;
	double GetTotalDefence() const;
	double GetMaxStamina() const;
	double GetStaminaRegen() const;
	forge::GearConfig GetGearConfig() const;
	// Lo mismo con su origen, para el desglose: primero la base y las disciplinas, y al final «Equipo» (1.5.4).
	forge::StatValue GetStatDetail(forge::PropertyType Type) const;
	FString DescribeSwap(int32 Uid) const;  // Qué mejora o empeora si te lo pones
	void TalkToSmith(AForgeSmith* Smith = nullptr);
	bool UiChooseFirstWeapon(forge::WeaponFamily Family);
	const forge::SmithQuest& GetSmithQuest() const { return SmithState; }
	FString GetQuestText() const;           // Vacío: encargo terminado
	bool SmithHasNews() const;
	static FLinearColor RarityColor(forge::Rarity Rarity);

	// ---- Inventario, comercio y conjuntos (hito 11, ForgeCharacterTrade.cpp) ----
	forge::Belongings GetBelongings() const;
	const forge::InventoryConfig& GetInventoryConfig() const { return InventorySettings; }
	const forge::TradeConfig& GetTradeConfig() const { return TradeSettings; }
	const forge::TradeState& GetTrade() const { return Trade; }
	const forge::PresetList& GetPresets() const { return Presets; }
	int32 GetCurrentPreset() const;  // El que llevas puesto tal cual; -1 si ninguno
	int32 GetSupplyCount(const std::string& Id) const;  // Lo que llevas encima
	const forge::RecoveryConfig& GetRecoveryConfig() const { return RecoverySettings; }
	const forge::RecoveryState& GetRecovery() const { return Recovery; }
	float GetDrinkFraction() const;  // 0 si no está tomando nada
	FString GetDrinkName() const;    // Lo que está tomando, o lo último que tomó
	void OpenCounter(AForgeCounter* Counter);
	AForgeCounter* GetCounter() const;
	bool UiBuy(const std::string& Id, int32 Count);
	bool UiSellStack(const std::string& Id, int32 Count, bool bSupply);
	bool UiSellGear(int32 Uid);
	bool UiMoveGear(int32 Uid, bool bToStorage);
	bool UiMoveSupply(const std::string& Id, int32 Count, bool bToStorage);
	bool UiStoreLooseGear();
	bool UiUseSupply(const std::string& Id);  // Tomar la poción o el alimento, o aprender el plano
	bool UiDiscard(const forge::InventoryEntry& Entry, int32 Count);  // Tirar: es definitivo
	bool UiSavePreset(int32 Index);
	bool UiClearPreset(int32 Index);
	bool StartPresetSwap(int32 Index);

	// ---- Mazmorra (hito 13, ForgeCharacterDungeon.cpp) ----
	forge::DungeonRun& GetDungeonRun() { return DungeonState; }
	const forge::DungeonRun& GetDungeonRun() const { return DungeonState; }
	AForgeDungeon* GetDungeonActor() const { return DungeonActor.Get(); }
	void UseRift(const AForgeRift* Rift);
	void OpenDungeonChest(int32 Room, const FVector& Where);
	void OnDungeonRoomEntered(int32 Room);
	void OnDungeonRoomCleared(int32 Room, bool bCompleted);
	void ReachBossDoor();
	void ReturnToDungeonEntry();  // Red de seguridad si se sale del suelo
	// Trampa: sin bloqueo ni XP; la esquiva la evita.
	void ReceiveTrapHit(double HealthShare, const FVector& From, const TCHAR* Label = TEXT("puas"), bool bStagger = true);
	// ---- Jefe (hito 14) ----
	void OnBossPhase(const AForgeBoss* Boss, int32 Phase);  // Fase 1: empieza el combate
	void OnBossDefeated(const AForgeBoss* Boss);
	float GetHurtGlow() const { return HurtGlow; }  // Borde rojo de la pantalla (0–1)
	void AddCameraShake(float Strength) { ShakeStrength = FMath::Max(ShakeStrength, Strength * CameraShakeScale); }

	// ---- Armas y habilidades (hito 6, GDD 1.2.4 y 1.6) ----
	forge::WeaponFamily GetActiveFamily() const { return ActiveFamily; }
	const forge::Weapon& GetActiveWeapon() const { return ActiveWeapon; }
	const forge::AbilityBook& GetAbilityBook() const { return Abilities; }
	// Golpe con pasos propios: sus piernas mandan sobre el ajuste de pies al suelo del Animation Blueprint.
	// Golpe a un enemigo bajo: cuánto hay que agacharse e inclinarse. false = golpe normal.
	bool GetLowReach(forge::LowReach& Out) const;
	forge::LowReachConfig GetLowReachConfig() const;
	// cm de más que se acerca a ese enemigo por ser bajo y estar cuesta abajo (0 en los demás casos).
	float GetLowCloser(const AActor* Target) const;
	bool WantsAttackLegs() const { return bAttackStepLegs && MoveState == EForgeMoveState::Attacking; }
	const forge::Cooldowns& GetCooldowns() const { return AbilityCooldowns; }
	const forge::Momentum& GetMomentum() const { return MomentumMeter; }
	int32 GetAffinityLevel() const { return ProgressionModel.level(forge::affinityOf(ActiveFamily)); }
	// ---- Menú lateral (ForgeMenu.cpp lo dibuja con Slate) ----
	bool IsMenuOpen() const { return MenuTab != EForgeMenuTab::None; }
	EForgeMenuTab GetMenuTab() const { return MenuTab; }
	void SetMenuTab(EForgeMenuTab Tab);
	const forge::Weapon& GetWeaponOf(forge::WeaponFamily Family) const { return Family == forge::WeaponFamily::Sword ? SwordWeapon : GauntletWeapon; }
	// Daño por golpe sin multiplicadores con el arma de esa familia (para las descripciones de habilidades).
	double GetBaseDamageFor(forge::WeaponFamily Family) const;
	// Acciones de la interfaz: devuelven false y explican el motivo encima del personaje.
	bool UiRaiseRank(const forge::AbilityDef& Def);
	bool UiResetPoints(forge::WeaponFamily Family);
	bool UiAssignSlot(const forge::AbilityDef& Def, int32 Slot);
	bool UiSwapSlots(int32 From, int32 To);
	bool UiClearSlot(int32 Slot);
	bool UiAssignItem(const std::string& ItemId, int32 Slot);  // Objeto de recuperación; Slot < 0: el primero libre
	const FString& GetMenuMessage(float& OutAlpha) const;
	float GetSwapFraction() const { return SwapLeft > 0.f ? 1.f - SwapLeft / FMath::Max(0.01f, WeaponSwapSeconds) : 0.f; }
	FString GetSwapTargetName() const;
	float GetStanceLeft() const { return MoveState == EForgeMoveState::Stance ? StanceLeft : 0.f; }
	bool IsUltimateActive() const { return UltimateLeft > 0.f; }
	bool CanEditAbilities() const;
	// Golpe de una onda o proyección (AForgeProjectile).
	void ApplyProjectileHit(AActor* Victim, const forge::AttackAction& Action, const FVector& Direction);

	// ---- Panel de pruebas: órdenes de consola (tecla º o ` para abrir la consola) ----
	UFUNCTION(Exec) void ForgeNivel(const FString& Disciplina, int32 Nivel);
	UFUNCTION(Exec) void ForgePerfil(const FString& Perfil);
	UFUNCTION(Exec) void ForgePeso(float Peso);
	UFUNCTION(Exec) void ForgeExportar();
	UFUNCTION(Exec) void ForgeMunecos(int32 Atacan);
	UFUNCTION(Exec) void ForgePatron(const FString& Patron);
	UFUNCTION(Exec) void ForgeMorir();
	UFUNCTION(Exec) void ForgeMateriales(int32 Cantidad);
	UFUNCTION(Exec) void ForgeBolsaTiempo(float Segundos);
	UFUNCTION(Exec) void ForgeMazmorra(int32 Dentro);
	UFUNCTION(Exec) void ForgeVerHitboxes(int32 Activo);  // Dibuja las hitboxes del arma durante los golpes
	UFUNCTION(Exec) void ForgeJefe();                          // A la puerta del jefe, con todo lo anterior limpio
	UFUNCTION(Exec) void ForgeFase(int32 Fase);                 // Deja al jefe con la vida de esa fase (1, 2 o 3)
	UFUNCTION(Exec) void ForgeAtaqueJefe(const FString& Letra);  // Su próximo ataque: Z, E, I, S, M o D
	UFUNCTION(Exec) void ForgeSemilla(const FString& Semilla);  // Semilla de la próxima mazmorra
	UFUNCTION(Exec) void ForgeGrieta();                         // La grieta se abre ya
	UFUNCTION(Exec) void ForgeLimpiar();                        // Limpia la sala en la que estás
	UFUNCTION(Exec) void ForgeReaparecer();
	UFUNCTION(Exec) void ForgeIrA(const FString& Zona);  // Hito 8: te lleva junto a una zona de enemigos
	UFUNCTION(Exec) void ForgeFichas(int32 Fichas);
	// Recolección (hito 9)
	UFUNCTION(Exec) void ForgeHerramienta(const FString& Id);  // bronce | acero | pico_acero...
	UFUNCTION(Exec) void ForgeDesgaste(float Usos);            // Desgaste de todas las herramientas (40 = empieza el riesgo)
	UFUNCTION(Exec) void ForgeRecursos();                      // Vetas y árboles vuelven a estar enteros
	UFUNCTION(Exec) void ForgeRecolectar(const FString& Id);   // Va al más cercano (cobre, pino...) y empieza
	// Fabricación (hito 10)
	UFUNCTION(Exec) void ForgeDar(const FString& Id, int32 Cantidad);       // cobre 10 | lingote_acero 5 | hoja_acero...
	UFUNCTION(Exec) void ForgeEquipar(const FString& Id);                   // hoja_acero | coraza_bronce...
	UFUNCTION(Exec) void ForgeArmadura(const FString& Metal);               // cuero | bronce | placas | acero: da y pone las cinco piezas; nada: se las quita
	UFUNCTION(Exec) void ForgePlano(const FString& Id);                     // hoja_anomalia | empunadura_ancestral
	UFUNCTION(Exec) void ForgeFabricar(const FString& Id, int32 Cantidad);  // Va a su estación y empieza
	UFUNCTION(Exec) void ForgePrimerArma(const FString& Arma);              // guanteletes | espada: elegirla en el encargo
	UFUNCTION(Exec) void ForgeGuantelete(const FString& Medida, float Valor);  // Ajustar el modelo: holgura, dedos, dorso, ancho, alto, largo, vuelo
	UFUNCTION(Exec) void ForgeHerrero();                                    // Hablar con el herrero
	// Inventario y comercio (hito 11)
	UFUNCTION(Exec) void ForgeMonedas(int32 Cantidad);                      // Suma (o resta) monedas
	UFUNCTION(Exec) void ForgeComerciante();                                // Va al puesto y lo abre
	UFUNCTION(Exec) void ForgeAlmacen();
	UFUNCTION(Exec) void ForgeVecino(const FString& Id);                    // Va junto a él y pulsa E: herrero | comerciante | almacen | carpintero | vigia
	UFUNCTION(Exec) void ForgeComprar(const FString& Id, int32 Cantidad);   // pocion 2 | carbon 5 | corte...
	UFUNCTION(Exec) void ForgeVender(const FString& Id, int32 Cantidad);    // hueso 3 | hoja_bronce
	UFUNCTION(Exec) void ForgeConjunto(int32 Numero, const FString& Accion);  // «1 guardar» o «1» para ponérselo
	UFUNCTION(Exec) void ForgePocion();
	UFUNCTION(Exec) void ForgeAcceso(int32 Ranura, const FString& Objeto);  // «5 pan»: pone el objeto en ese acceso directo; sin objeto lo vacía
	UFUNCTION(Exec) void ForgeQuitar(const FString& Ranura);                // guanteletes | hoja | empunadura | cabeza | torso | piernas
	UFUNCTION(Exec) void ForgeTirar(const FString& Id, int32 Cantidad);     // hueso 3 | yelmo_bronce
	UFUNCTION(Exec) void ForgeBotin(const FString& Pieza, int32 Elite);     // Equipo de enemigo: espada | guanteletes | armadura
	UFUNCTION(Exec) void ForgeReponer();                                    // El comerciante repone ya
	// Efectos y sonidos (ForgeCharacterFeel.cpp)
	UFUNCTION(Exec) void ForgeEfecto(const FString& Id, float Segundo);     // Sin segundo lo reproduce; con él, lo deja congelado
	UFUNCTION(Exec) void ForgeSonido(const FString& Id);
	UFUNCTION(Exec) void ForgeEfectos(int32 Activos);
	UFUNCTION(Exec) void ForgeAnime(int32 Activo);                          // 1: combate anime; 0: el de antes
	UFUNCTION(Exec) void ForgeRomper();                                     // Rompe la guardia del enemigo de delante
	UFUNCTION(Exec) void ForgeVolumen(float Volumen);                       // 0 a 2
	UFUNCTION(Exec) void ForgeEnemigos(int32 Activos);
	UFUNCTION(Exec) void ForgeArma(const FString& Arma);
	UFUNCTION(Exec) void ForgeEspada(const FString& Hoja, const FString& Empunadura);
	UFUNCTION(Exec) void ForgeAfinidad(int32 Nivel);
	UFUNCTION(Exec) void ForgeHabilidad(int32 Ranura, const FString& Id);
	UFUNCTION(Exec) void ForgeImpetu(float Valor);
	UFUNCTION(Exec) void ForgeEnfriamientos(int32 Activos);
	UFUNCTION(Exec) void ForgeUsar(int32 Ranura);  // 1-8 acceso directo (habilidad u objeto), 0 definitiva (pruebas sin teclado)
	UFUNCTION(Exec) void ForgeEspadaPose(float X, float Y, float Z, float Pitch, float Yaw, float Roll);
	// Partida (hito 7, GDD 14.4): solo autoguardado; estas órdenes informan o cambian de ranura, no guardan a mano.
	UFUNCTION(Exec) void ForgePartida();                              // Estado del guardado
	UFUNCTION(Exec) void ForgeRanura(const FString& Nombre);          // Cambia de personaje (guarda el actual y carga el otro)
	UFUNCTION(Exec) void ForgePartidaNueva(const FString& Confirmar); // «ForgePartidaNueva si»: personaje nuevo en esta ranura
	UFUNCTION(Exec) void ForgeBuild(const FString& Perfil, float Horas); // equilibrado | esquiva | tanque, tras N horas de combate

	// ---- Lectura para el HUD: partida y subidas de nivel ----
	struct FLevelBanner
	{
		FString Text;
		float TimeLeft = 0.f;
	};
	const TArray<FLevelBanner>& GetLevelBanners() const { return LevelBanners; }
	const FString& GetSaveSlot() const { return SaveSlot; }
	double GetPlayedSeconds() const { return PlayedSeconds; }
	int64 GetSaveCount() const { return SaveCount; }
	double GetSecondsSinceSave() const { return Autosave.sinceLastSave(); }
	const FString& GetSaveNotice(float& OutAlpha) const;

	// ---- Ajustes (Config/DefaultGame.ini, sección [/Script/ProjectForge.ForgeCharacter]) ----
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float WalkSpeed = 220.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float RunSpeed = 500.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float SprintSpeed = 760.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float SprintStaminaPerSecond = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float SprintHoldThreshold = 0.25f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float JumpVelocity = 520.f;

	// Esquiva: distancia (cm), duración e invulnerabilidad por clase de peso (2.3).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float DodgeStaminaCost = 20.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float DashDistance = 500.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float DashDuration = 0.20f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float DashInvulnerability = 0.20f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float RollDistance = 420.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float RollDuration = 0.45f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float RollInvulnerability = 0.25f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float HopDistance = 260.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float HopDuration = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float HopInvulnerability = 0.15f;
	// Peso extra de prueba (ForgePeso), además del equipo puesto; clase ligera < 8, media < 16, pesada.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float TestEquipmentWeight = 0.f;
	// Animación de la esquiva por clase de peso: ligera (dash), media (rodada), pesada (salto corto). Vacía: locomoción.
	// Animación de la esquiva según hacia dónde va respecto a donde mira: delante, atrás, izquierda, derecha.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") TArray<FSoftObjectPath> DodgeAnimPaths;
	// Esquive a ras de suelo (Paola, 25 dic), en el mismo orden. Los primeros SlideTravelSeconds son el recorrido; el resto, la frenada.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") TArray<FSoftObjectPath> SlideAnimPaths;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float SlideTravelSeconds = 0.2f;
	// Con un enemigo fijado: distancia a su cuerpo a la que se acaba si se empezó más cerca, y cuánto se rodea como mucho.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float SlideNearEnd = 230.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float SlideOrbitDegrees = 100.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float SlideFloorReach = 60.f;  // cm a cada lado en los que se mira la cuesta para tumbarse
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") float DramaGray = 1.f;  // Color que pierde el mundo en el esquive perfecto (0–1)
	// La esquiva no gira al personaje: mantiene la guardia y sale hacia el lado pedido (se gira al terminar).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") bool bDodgeKeepsFacing = true;
	// Reacción al recibir un golpe sin bloquear: delante, detrás, izquierda, derecha (se elige por la dirección).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") TArray<FSoftObjectPath> HitReactAnimPaths;

	// Escalada libre (6.2). Desactivada por Paola el 27 dic hasta refinarla; se reactiva con bClimbEnabled.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") bool bClimbEnabled = false;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbSpeed = 160.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbStaminaPerSecond = 6.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbJumpStaminaCost = 15.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbJumpVelocity = 450.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbDetectDistance = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float MinClimbSurfaceAngle = 45.f;  // inclinación mínima (90 = pared)
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbGrabWindow = 1.0f;     // s tras pulsar Espacio en que se agarra

	// Jadeo provisional durante el agotamiento.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Agotamiento") float BreathRate = 1.6f;        // jadeos por segundo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Agotamiento") float BreathDepth = 2.5f;       // cm
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Agotamiento") float BreathHunchDegrees = 6.f;

	// Cámara y fijado (2.9).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float CameraDistance = 420.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float LockOnRange = 2000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float LockOnBreakRange = 2800.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float LockOnTurnSpeed = 10.f;

	// Golpes (hito 3). Arma de prueba: guanteletes de bronce.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float WeaponDamage = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float WeaponStrengthWeight = 0.5f;  // Fuerza/Agilidad 50/50
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float StatCritChance = 0.05f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float LungeSpeed = 350.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float AssistRange = 350.f;  // Orientación suave sin fijar (2.9)
	// Un enemigo roto cuenta como si estuviera estos cm más cerca: con varios delante, el golpe va a rematarlo.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float BrokenTargetBonus = 200.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float ChargedFollowRange = 120.f;  // cm que el Puño plantado persigue a un roto
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float HitstopScale = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float AttackTimeScale = 1.4f;  // >1 = golpes más pausados
	// Fracción de la recuperación tras el último impacto que debe pasar antes de que salga el golpe ya pulsado:
	// con clics rápidos el combo sigue su ritmo en vez de esperar a que acabe cada animación.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float ComboCancelFraction = 0.3f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float CameraShakeScale = 1.f;
	// Respuesta de los controles (1 ene, pulido del combate).
	// El golpe sale al pulsar, no al soltar. Si se sigue pulsando espera preparado, StrikeHoldBefore s antes de llegar, hasta
	// saber si es un golpe cargado. Un clic corto casi no espera: el golpe llega StrikeHoldBefore s después de soltar, como pronto.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Controles") bool bAttackOnPress = true;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Controles") float StrikeHoldBefore = 0.075f;
	// s que se recuerda una habilidad o un clic pulsados mientras no se podía (esquivando, parando o tambaleándose). 0 = no se recuerda.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Controles") float InputBufferSeconds = 0.35f;
	// Parte de la recuperación tras la que andar ya corta el golpe del combo, y la de habilidades y remates. 1 = nunca antes.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Controles") float MoveCancelCombo = 0.55f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Controles") float MoveCancelAbility = 0.7f;
	// Rapidez (1/s) con la que se ve girar al cuerpo hacia el enemigo; el golpe apunta bien desde el primer instante. 0 = de golpe.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Controles") float StrikeTurnRate = 35.f;
	// Hasta dónde hay que mirar si pelea alguien más: con compañía, romper a un enemigo corriente no frena el mundo.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") float CrowdRange = 1200.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") TArray<FSoftObjectPath> ComboAnimPaths;
	// Puesta en escena de anime (forge/Drama.h), solo con guanteletes. Cada parte va de 0 (sin ella) a 1.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") bool bAnimeCombat = true;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") float DramaSlowMotion = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") float DramaCameraMove = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") float DramaImpactFrame = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") float DramaGhosts = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") float DashShowDistance = 35.f;  // cm de más que cruza un golpe del combo desde los que deja silueta y polvo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") float DramaDim = 0.45f;  // Cuánto se oscurece la escena en el silencio
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Anime") TArray<FSoftObjectPath> AnimeComboAnimPaths;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") FSoftObjectPath ChargedAnimPath;
	// Pose mientras se carga (guanteletes): su tiempo, de 0 a 1 s, es la fracción de carga.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") FSoftObjectPath ChargePoseAnimPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") FSoftObjectPath CounterAnimPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float GapCloseStopDistance = 110.f;
	// Distancia a la que se planta el personaje al golpear, como fracción del alcance del golpe: con la espada
	// pega desde más lejos que con los puños en vez de acercarse igual (avance y acercamientos se paran ahí).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float AttackSpacing = 0.75f;
	// Con espada, más cerca: golpea la hoja de verdad y sin animaciones propias no llega a su alcance nominal.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float SwordAttackSpacing = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float CounterDashDuration = 0.2f;  // s del dash hacia el enemigo  // cm del objetivo al acabar el acercamiento
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float HitHeight = 150.f;  // cm de media altura del volumen de golpe (alcanza enemigos lanzados al aire)
	// Hitboxes del arma: los golpes de un objetivo conectan si el arma (puños/pies o la hoja) lo toca durante la
	// ventana alrededor del momento del impacto. Las áreas (giros) y las ondas siguen con su volumen propio.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") bool bWeaponHitboxes = true;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float HitboxLeadSeconds = 0.12f;   // Antes del impacto
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float HitboxTrailSeconds = 0.10f;  // Después del impacto
	// Si el puño toca al enemigo antes del fotograma de impacto, el golpe (micro-pausa, sacudida y daño) se aplica
	// al llegar a ese fotograma, con el brazo estirado: si no, la pausa cae a mitad del recorrido y no se siente.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") bool bHitOnContactFrame = true;
	// Golpes a enemigos bajos (forge/LowReach.h): por debajo de LowReachTop (cm de alto) el puño baja hasta ellos. 0 = nunca.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachTop = 115.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachAim = 0.68f;      // A qué parte de su altura
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachMaxDrop = 32.f;   // cm que baja la cadera
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachMaxBend = 38.f;   // Grados del torso
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachArm = 28.f;       // cm que baja el brazo solo, sin mover el cuerpo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float BodyStepBackSpeed = 450.f; // cm/s al apartarse del morro de un animal
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachRange = 260.f;    // cm: más lejos no se agacha
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachShift = 0.35f;    // cm que avanza la cadera por cada cm que baja
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachMinHip = 56.f;    // cm: la cadera no baja de aquí
	// Cuesta abajo: grados de más que se inclina el torso, cm de más que baja la cadera y cm que el hitbox llega por debajo del
	// puño, solo con el enemigo al menos LowReachSlackFrom cm más abajo que tú.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachDownBend = 20.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachDownHip = 14.f;
	// Y se planta más cerca: cm por cada cm que el enemigo bajo está por debajo, con un tope. LowReachStepStretch: cuánto pueden
	// alargarse los pasos del golpe para llegar ahí. ChannelStepMax: cm que la Ráfaga, que no da pasos, se acerca al empezar.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachDownClose = 0.3f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachDownCloseMax = 20.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachDownCloseLong = 0.4f;  // Parte de eso con un animal largo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachUpMax = 60.f;    // cm que sube el puño contra uno bajo cuesta arriba
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachStepStretch = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float ChannelStepMax = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachSlack = 25.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float LowReachSlackFrom = 15.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") TArray<FName> GauntletHitBones = {TEXT("hand_r"), TEXT("hand_l"), TEXT("foot_r"), TEXT("foot_l")};
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float GauntletHitRadius = 23.f;  // cm alrededor de cada puño o pie
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") int32 SwordHitSamples = 5;     // Puntos a lo largo de la hoja
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate|Hitbox") float SwordHitRadius = 12.f;   // cm alrededor de la hoja

	// Armas y habilidades (hito 6). La espada es la hoja y la empuñadura equipadas (hito 10).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") FString StartWeapon = TEXT("guanteletes");
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") float WeaponSwapSeconds = 1.2f;  // Cambio de preset (2.4: 1–1,5 s, sin pausa)
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") TArray<FSoftObjectPath> SwordComboAnimPaths;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") FSoftObjectPath SwordChargedAnimPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") FSoftObjectPath SwordCounterAnimPath;
	// Animación de cada habilidad: «id|ruta».
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") TArray<FString> AbilityAnims;
	// Espada en la mano: postura calculada con los nudillos del maniquí, o la de abajo si está desactivada.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") bool bSwordAutoPose = true;
	// Guantelete «Articulado» en las manos: medidas en cm sobre el cuerpo y colores por objeto.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") float GauntletClearance = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") float GauntletFingerRadius = 0.95f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") float GauntletHandHeight = 1.55f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") float GauntletWristWidth = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") float GauntletWristHeight = 2.4f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") float GauntletCuffLength = 14.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") float GauntletCuffFlare = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") TArray<FString> GauntletLooks;  // «objeto|metal r,g,b|remates r,g,b|rugosidad»
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") FVector SwordOffset = FVector::ZeroVector;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") FRotator SwordRotation = FRotator::ZeroRotator;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") float SwordVisualLength = 95.f;  // cm de hoja
	// cm de mango a la vista por empuñadura: una mano, mano y media, dos manos (el alcance real lo da la pieza).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Armas") TArray<float> SwordGripLengths = {12.f, 20.f, 32.f};
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Habilidades") bool bUltimateInvulnerable = true;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Habilidades") float AbilityDashDuration = 0.18f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Habilidades") float AbilityDashNoTarget = 350.f;  // cm si no hay objetivo
	// Ráfaga (habilidad de mantener): el bucle de la animación tiene un puño cada tanto, el primero en este instante.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Habilidades") float ChannelLoopPunchInterval = 0.2f;
	// Pasos del combo (movimiento raíz): las piernas de la animación encima del ajuste de pies, y cuánto más cerca
	// (cm) que la distancia del arma pueden llevar los pasos antes de cortar el avance.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") bool bAttackStepLegs = true;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float AttackStepOverlap = 0.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Habilidades") float ChannelLoopFirstContact = 0.1f;

	// Defensa (hito 4, GDD 1.5.3 y 2.3). Arma de prueba: guanteletes, estabilidad 0,6 = bloquea el 60 %.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float BlockStability = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float BlockWalkSpeed = 260.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float EquipmentDefence = 0.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float PerfectBlockWindow = 0.20f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float PerfectBlockRetapLockout = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float ParryWindow = 0.18f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float ParryFailRecovery = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float ParryBreakImpact = 120.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float PerfectDodgeWindow = 0.15f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float GuardBreakSeconds = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float StaggerSeconds = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float PlayerStability = 35.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float CounterWindow = 1.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float KnockbackSpeed = 450.f;

	// Recolección (hito 9, GDD 1.2.3 y 4.2).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") float GatherStrikeSeconds = 1.1f;
	// Dónde cae la punta del pico en el impacto (cm): por delante del personaje, y altura en picar, picar_medio y picar_bajo.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") float PickTipForward = 70.f;
	// Si ahí no hay roca, cuánto más adentro se mira (el borde de las rocas altas queda a veces a unos cm de la punta).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") float PickTipSlack = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") TArray<double> PickTipHeights = {60.0, 40.0, 8.0};
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") float GatherProcessSeconds = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") float GatherPreciseBefore = 0.16f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") float GatherPreciseAfter = 0.08f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") float GatherPreciseProgress = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") float GatherStaminaPerStrike = 6.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recoleccion") float ToolBreakPerWear = 0.01f;

	// Fabricación (hito 10, GDD 1.2.4). La franja del golpe preciso es la misma que al recolectar.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Fabricacion") float CraftProcessSeconds = 3.f;     // s por unidad procesada
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Fabricacion") float CraftStrikeSeconds = 1.1f;     // s por golpe
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Fabricacion") float CraftComponentStrikes = 4.f;   // Golpes de una hoja o empuñadura
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Fabricacion") float CraftEquipmentStrikes = 5.f;   // Golpes de lo demás
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Fabricacion") float CraftUniqueChance = 0.0001f;   // 0,01 % fijo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Fabricacion") float CraftSupplementWeight = 3.f;   // Peso de su propiedad en el sorteo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Fabricacion") float GearRevealSeconds = 30.f;      // s de combate para revelar propiedades
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Fabricacion") int32 SmithGiftIngots = 1;           // Lingotes que da el herrero al empezar

	// Inventario y comercio (hito 11, GDD bloques 3 y 9).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Comercio") int32 InventorySlots = 40;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Comercio") int32 InventoryMaxStack = 999;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Comercio") float SellRate = 0.5f;            // Lo que paga sobre el valor
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Comercio") float RestockHours = 1.f;         // Horas jugadas entre reposiciones
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Comercio") TArray<FString> MerchantPrices;   // «objeto|precio|existencias»
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Comercio") TArray<FString> MaterialValues;   // «material|valor»
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Comercio") TArray<FString> RecoveryItems;    // «objeto|vida|estamina|reparto|uso|espera»

	// Muerte y bolsa recuperable (hito 5, GDD 2.6).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float DeathScreenSeconds = 4.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float BagLifetimeHours = 24.f;       // Horas de juego jugado
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float SafeZoneRadius = 3500.f;       // cm: el pueblo asegura lo recogido
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float BagPickupRadius = 250.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") int32 DungeonAttempts = 3;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float DungeonExitHoldSeconds = 1.f;  // Mantener G para salir

	// Mazmorra de anomalía (hito 13, GDD 2.8 y bloque 7). PROVISIONAL.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") int32 DungeonLevel = 4;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") int32 DungeonMinRooms = 6;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") int32 DungeonMaxRooms = 10;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float DungeonReopenSeconds = 600.f;     // Tras completarla
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float DungeonAbandonedSeconds = 120.f;  // Tras salir sin completarla
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float DungeonTrapChance = 0.35f;        // Por pasillo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float RewardGearChance = 0.45f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float RewardWeaponChance = 0.20f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float RewardPlanChance = 0.06f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") bool bClimbInDungeon = false;  // Trepar un muro dejaría a los enemigos sin poder alcanzarte

	// Guardado (hito 7, GDD 14.4 y 14.5): Saved/Partidas/<ranura>.partida, con copias rotativas.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Partida") FString SaveSlot = TEXT("Personaje1");
	// Las herramientas de pruebas (ForgeNivel, ForgeAfinidad, ForgePerfil, ForgeBuild) pasan a esta ranura para no tocar la partida.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Partida") FString TestSaveSlot = TEXT("Pruebas");
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Partida") bool bLoadSaveOnStart = true;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Partida") bool bRestoreSavedPosition = true;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Partida") float AutosaveIntervalSeconds = 120.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Partida") float AutosaveMinGapSeconds = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Partida") int32 SaveBackupCount = 3;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Partida") float LevelBannerSeconds = 3.f;

	// Malla del maniquí (rutas que deja Tools/ImportEngineContent.ps1). Vacías: se ve un cilindro gris.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Aspecto") FSoftObjectPath MeshPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Aspecto") FSoftClassPath AnimClassPath;
	// Copia del Animation Blueprint con UForgeAnimInstance de padre (Tools/Editor/create_forge_abp.py): permite poses
	// sobre la locomoción (la de carga). Si no existe en este PC se usa AnimClassPath.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Aspecto") FSoftClassPath ForgeAnimClassPath;

protected:
	virtual void BeginPlay() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void BuildInput();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void JumpPressed();
	void ShiftPressed();
	void ShiftReleased();
	void ToggleLockOn();
	void SwitchTarget(const FInputActionValue& Value);

	void StartDodge();
	void UpdateDodge(float DeltaSeconds);
	// Esquive a ras de suelo (forge/Dodge.h): el recorrido se fija al salir y con un enemigo fijado se adapta a él.
	bool UsesSlide() const { return bAnimeCombat && SlideAnims.Num() == 4; }
	void StartSlide(const FVector& Direction, float Distance, float Duration);
	void UpdateSlide(float DeltaSeconds);
	void FeelSlide();
	void FeelWind();  // Aire que dejan atrás la cabeza, las manos, el pecho y el pie
	// Esquive perfecto: el mundo se frena y pierde el color; el jugador no.
	void StagePerfect(const forge::Staging& Stage);  // También el parry y la preparación del contraataque
	void UpdateDodgeGray(double WorldSpeed);
	void EndDodgeSlow();
	void UpdateSprint(float DeltaSeconds);
	void UpdateSpeed();

	bool FindClimbSurface(FHitResult& OutHit) const;
	void TryStartClimb();
	void StartClimb(const FHitResult& Wall);
	void UpdateClimb(float DeltaSeconds);
	void StopClimb(bool bMantle);

	TArray<AActor*> GatherLockTargets() const;
	void UpdateLockOn(float DeltaSeconds);

	void GrantStaminaExperience();
	void AttackPressed();
	void LightAttack();
	bool StartAnswer();  // Contraataque de anime: el esquive perfecto o el parry siguen en el golpe
	void AttackReleased();
	void TogglePanel();
	void StartAttack(const forge::AttackAction& Action, UAnimSequence* Anim, const forge::AbilityDef* Ability = nullptr);
	void UpdateAttack(float DeltaSeconds);
	void CancelAttack();
	AActor* FaceAttackTarget();
	void TurnTo(const FRotator& Facing);
	void PressAttack();
	void UpdateAttackPress();
	bool HoldsStrike() const;
	bool CanBufferInput() const;
	void BufferInput(int32 What);
	void UpdateInputBuffer();
	bool HasCrowd(const AActor* Victim) const;
	double DistanceTo2D(const AActor* Target) const;
	double GroundSlant(const AActor* Target) const;  // cm por el suelo por cada cm en horizontal, con el objetivo cuesta abajo
	float StopDistanceFor(double Reach, const AActor* Target = nullptr) const;
	void SetDashBraking(bool bDash);
	AActor* FindGapCloseTarget(double Range) const;
	void PerformHitCheck();
	bool UsesWeaponHitbox() const;
	void GatherHitboxPoints(TArray<FVector>& Out, float& Radius) const;
	void UpdateWeaponHitbox();
	void ApplyHitboxVictims(const TArray<AActor*>& Victims);
	void StartHitstop(float Seconds, AActor* Other, bool bStruck = false);  // bStruck: Other es quien recibe el golpe, y tiembla
	void UpdateHitstop();
	void UpdateCameraShake(float DeltaSeconds);
	void GrantCombatExperience(const forge::HitOutcome& Outcome, const forge::AttackAction& Action);
	bool ApplyHitTo(AActor* Victim, const forge::AttackAction& Action, const FVector& Direction, bool bCounter, bool bFromProjectile);

	// Efectos y sonidos: solo aspecto (ForgeCharacterFeel.cpp). Los del ataque, de momento, solo con guanteletes.
	bool FeelsFists() const { return ActiveFamily == forge::WeaponFamily::Gauntlets; }
	void FeelImpact(AActor* Victim, const forge::AttackAction& Hit, const forge::HitOutcome& Outcome, const FVector& Direction, bool bFromProjectile);
	void FeelRelease();          // En cada impacto de la acción, toque a alguien o no
	void FeelDash(const FVector& Direction, bool bStrike);
	void FeelStance();
	void FeelDefense(const forge::DefenseOutcome& Out, double Taken, const FVector& Away, AActor* From, const std::string& HitSound);
	void FeelHurt(double Severity, const FVector& Away);
	void FeelSteps(float DeltaSeconds);
	void FeelCharge();
	void FeelTrails();
	void FeelAura(float DeltaSeconds);
	void UpdateFeel(float DeltaSeconds);
	// Puesta en escena (ForgeCharacterDrama.cpp)
	void SetupDrama();
	void RefreshComboStyle();    // Relámpago, o el combo anterior con «ForgeAnime 0»
	bool UsesDrama() const;
	void StartComboHit();        // Golpe ligero que toca, o el remate si el enemigo está roto
	// true si ya ha puesto la micro-pausa del golpe.
	bool StageImpact(AActor* Victim, const forge::AttackAction& Hit, const forge::HitOutcome& Outcome, const FVector& Direction, bool bFromProjectile);
	void ShowImpactFrame(AActor* Victim, float Seconds);
	void HideImpactFrame();
	void LeaveGhost(float Life, float Strength, const FLinearColor& Color);
	void UpdateGhosts(float RealDelta);
	void UpdateDrama();
	void StopSlowMotion();
	void KickCamera(const FVector& Direction, float Centimeters);
	FVector FeelFeet() const;    // Punto del suelo entre los pies
	FVector FeelBone(const TCHAR* Bone) const;

	// Armas y habilidades (ForgeCharacterAbilities.cpp)
	void SetupWeapons();
	void EquipFamily(forge::WeaponFamily Family);
	void RefreshWeaponStats();
	void CheckAffinityUnlocks(int32 LevelBefore, forge::WeaponFamily Family);
	UAnimSequence* ComboAnimFor(int32 Step) const;
	UAnimSequence* ChargedAnimFor() const;
	UAnimSequence* CounterAnimFor() const;
	UAnimSequence* AbilityAnimFor(const forge::AbilityDef& Def) const;
	void StartDashStrike(const forge::AttackAction& Strike, UAnimSequence* Anim, double Range, const forge::AbilityDef* Ability, bool bDashWithoutTarget);
	void SlotPressed(int32 Slot);
	void SlotReleased(int32 Slot);
	// Ráfaga y demás habilidades de mantener (forge::ChannelRun).
	void StartChannel(const forge::AbilityDef& Def, int32 Rank);
	void UpdateChannel(float DeltaSeconds);
	void EndChannel();
	void StepInDownhill(float DeltaSeconds);
	// Animación extra de una habilidad («id_sufijo» en AbilityAnims: _avance, _contra, _remate…) o de una clave suelta.
	UAnimSequence* AbilityExtraAnim(const forge::AbilityDef* Def, const TCHAR* Suffix) const;
	UAnimSequence* NamedAnim(const TCHAR* Key) const;
	void UltimatePressed();
	void SwapPressed();
	void SkillMenuPressed();
	void InventoryMenuPressed();
	bool CheckSlotEdit();
	void ShowMenuMessage(const FString& Text);
	bool CanCastNow() const;
	bool TryCastAbility(const forge::AbilityDef& Def, bool bUltimate);
	void ExecuteAbility(const forge::AbilityDef& Def, int32 Rank);
	void StartStance(const forge::AbilityDef& Def, int32 Rank);
	void EndStance();
	void UpdateAbilities(float DeltaSeconds);
	void FireVolley();
	void AttachSwordVisual();
	void RefreshGauntletVisual();
	void AddMomentum(double Amount);
	double SessionTime() const;
	FString ExportMetrics();
	void UpdateExhaustionBreathing(float DeltaSeconds);

	void BlockPressed();
	void BlockReleased();
	void ParryPressed();
	void UpdateDefense(float DeltaSeconds);
	void StartStagger(float Seconds, const FVector& FromDirection);
	void ReturnToIdleState();
	void ApplyAwards(const forge::XpAwards& Awards, const char* Origin);
	void ShowFloatingText(const FVector& Location, const FString& Text, const FLinearColor& Color, float Scale);

	// Partida (ForgeCharacterSave.cpp)
	FString SaveFilePath(const FString& Slot) const;
	bool LoadGame();
	bool SaveGame(forge::SaveTrigger Why);
	forge::SaveData CaptureSave() const;
	void ApplySave(const forge::SaveData& Data);
	void ResetToNewCharacter();
	void RefreshAfterProgressChange(bool bAutoEquip);
	void UpdateAutosave(float DeltaSeconds);
	void SyncWatchedLevels();
	void RequestSave(forge::SaveTrigger Why) { Autosave.request(Why); }
	// Las herramientas de pruebas no tocan la partida real: pasan a la ranura de pruebas con una copia del personaje.
	void EnsureTestSlot();
	void ShowSaveNotice(const FString& Text);

	// Recolección (ForgeCharacterGathering.cpp)
	forge::GatheringConfig GetGatheringConfig() const;
	void UpdateGather(float DeltaSeconds);
	void FinishGather(const forge::ResourceDef& Def, double PreciseShare, const FVector& Where);
	void InterruptGather();
	void PressPrecise();
	void PlayGatherAnim(const TCHAR* Key, float Seconds);
	void ShowTool(const forge::ToolDef* Tool);  // nullptr: la guarda y vuelve el arma
	void RefillBasicTools();
	void AttachToolPivot();

	// Fabricación y equipo (ForgeCharacterCrafting.cpp)
	forge::GauntletConfig GetGauntletConfig() const;
	void RefreshEquipment();  // Rehace armas y cifras con lo que hay puesto
	void ResetEquipment();    // Personaje nuevo
	void CheckFirstWeapon();
	void UpdateEquipment(float DeltaSeconds);
	void UpdateCraft(float DeltaSeconds);
	bool FinishCraftUnit(const FVector& Where);
	void StopCraft(bool bFinished);
	void ShowCraftTool(const forge::RecipeDef& Recipe);
	int32 GiveTestGear(const std::string& Id);

	// Inventario, comercio y conjuntos (ForgeCharacterTrade.cpp)
	void SetupTrade();
	void ResetTrade();
	void UpdateTrade(float DeltaSeconds);
	bool CheckCounter(bool bMerchant);
	bool FinishSale(const forge::TradeResult& Result, const FString& Name, const std::string& Id, const char* Kind);
	bool FinishMove(forge::MoveResult Result);
	void QuickItemPressed();
	void UseRecovery(const std::string& Id);
	bool CanDrinkNow() const;
	bool HandsBusy() const { return SwapLeft > 0.f || DrinkLeft > 0.f; }  // Cambiando de arma o bebiendo: no se ataca
	void InterruptHands();
	bool CanStartSwap() const;
	void FinishPresetSwap();
	void CollectLoot(const std::vector<forge::LootItem>& Loot, bool bElite, const FVector& Where);
	int32 CollectMaterial(const std::string& Id, int32 Count);  // Devuelve cuántas cabían
	AForgeCounter* GoToCounter(bool bMerchant);

	void Die();
	void Respawn();
	void UpdateDeathAndOuting(float DeltaSeconds);
	void UpdateDeathPose(float DeltaSeconds);
	void InteractPressed();
	void ExitPressed();
	void ExitReleased();
	void ExitDungeon();
	void SetupDungeon();
	void EnsureDungeonSeed();
	bool EnterDungeon();
	void RaiseDungeon();   // Construye en el mundo la mazmorra de DungeonState
	void RemoveDungeon();
	void MoveHeroTo(const FVector& Where, float Yaw, bool bFade);
	bool RestoreDungeonPose(const forge::SaveData& Data);
	void SpawnBag(const FVector& Location);
	void DestroyBag();
	bool IsValidTarget(const AActor* Actor) const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> FollowCamera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PlaceholderBody;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> SwordPivot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SwordBladeMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SwordGuardMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SwordGripMesh;
	UPROPERTY() FForgeGauntletVisual GauntletVisual;
	UPROPERTY() FForgeArmourVisual ArmourVisual;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ToolPivot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ToolHandleMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ToolHeadMesh;

	UPROPERTY() TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TObjectPtr<UInputAction> JumpAction;
	UPROPERTY() TObjectPtr<UInputAction> ShiftAction;
	UPROPERTY() TObjectPtr<UInputAction> LockOnAction;
	UPROPERTY() TObjectPtr<UInputAction> SwitchTargetAction;
	UPROPERTY() TObjectPtr<UInputAction> AttackInputAction;
	UPROPERTY() TObjectPtr<UInputAction> PanelAction;
	UPROPERTY() TObjectPtr<UInputAction> BlockAction;
	UPROPERTY() TObjectPtr<UInputAction> ParryAction;
	UPROPERTY() TObjectPtr<UInputAction> InteractAction;
	UPROPERTY() TObjectPtr<UInputAction> ExitAction;
	UPROPERTY() TArray<TObjectPtr<UInputAction>> SlotActions;
	UPROPERTY() TObjectPtr<UInputAction> UltimateAction;
	UPROPERTY() TObjectPtr<UInputAction> SwapAction;
	UPROPERTY() TObjectPtr<UInputAction> QuickItemAction;
	UPROPERTY() TObjectPtr<UInputAction> SkillMenuAction;
	UPROPERTY() TObjectPtr<UInputAction> InventoryMenuAction;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> ComboAnims;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> AnimeComboAnims;
	UPROPERTY() TObjectPtr<UAnimSequence> ChargedAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> ChargePoseAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> CounterAnim;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> SwordComboAnims;
	UPROPERTY() TObjectPtr<UAnimSequence> SwordChargedAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> SwordCounterAnim;
	UPROPERTY() TMap<FString, TObjectPtr<UAnimSequence>> LoadedAbilityAnims;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> DodgeAnims;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> HitReactAnims;
	void PlayHitReact(const FVector& FromAttacker);

	forge::Progression ProgressionModel{forge::defaultProgressionConfig()};
	forge::ExperienceConfig ExperienceSettings;
	forge::AttributeConfig AttributeSettings;
	forge::Stamina StaminaModel;
	double Health = 100.0;

	EForgeMoveState MoveState = EForgeMoveState::Walking;
	FVector2D MoveInput = FVector2D::ZeroVector;
	bool bShiftHeld = false;
	float ShiftHeldTime = 0.f;
	bool bSprinting = false;

	FVector DodgeVelocity = FVector::ZeroVector;
	float DodgeTimeLeft = 0.f;
	forge::DodgePath SlidePath;
	bool bSliding = false;
	bool bSlideBraking = false;    // Sin el frenado de andar mientras se desliza
	float SlideElapsed = 0.f;
	float SlideDuration = 0.2f;
	float SlideMarkLeft = 0.f;     // cm hasta la próxima marca en el suelo
	FVector SlideFrom = FVector::ZeroVector;  // Pies en el fotograma anterior
	TArray<FVector> SlidePoints;   // Puntos del cuerpo en el fotograma anterior: estelas de aire
	TWeakObjectPtr<UAnimMontage> SlideMontage;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> SlideAnims;
	float InvulnerableTime = 0.f;

	FVector ClimbNormal = FVector::ZeroVector;
	float ClimbGrabTimeLeft = 0.f;
	bool bClimbableAhead = false;

	float BreathBlend = 0.f;
	float BreathPhase = 0.f;
	float FloorGap = 0.f;  // cm entre la cápsula y el suelo

	TWeakObjectPtr<AActor> LockedTarget;

	// Combate
	forge::WeaponMoveset Moveset = forge::gauntletMoveset();  // Copia del arma activa (con el reinicio del combo escalado)
	forge::ComboTracker Combo;
	forge::Random Rng{20261216};
	forge::MetricsLog Metrics;
	forge::AttackAction CurrentAttack;
	float AttackElapsed = 0.f;
	float CurrentLungeSpeed = 0.f;
	// Objetivo del golpe en curso y distancia a la que hay que plantarse: frena el avance de la animación
	// (las del maniquí traen movimiento raíz) para no acabar encima del enemigo con un arma larga.
	TWeakObjectPtr<AActor> AttackTarget;
	float AttackStopDistance = 0.f;
	bool bAttackRootMotion = false;  // La animación del golpe trae sus pasos (el avance sale de ella)
	void HoldAttackSpacing();
	void UpdateComboPose();
	bool bHoldLedge = false;  // Durante un golpe del combo anime no se sale de los bordes
	TWeakObjectPtr<UAnimMontage> ComboMontage;  // Golpe del combo cuya pose espera al siguiente clic
	void ChaseTarget(float DeltaSeconds);  // Golpes cuyo avance lo lleva el código fotograma a fotograma (EChase)
	// Cruce: salta o da el paso, se clava cargando y cruza en el latigazo. Seguir: Puño plantado a un enemigo recién roto que recula.
	enum class EChase : uint8 { None, Cross, Follow, Answer };
	EChase Chase = EChase::None;
	FQuat AnswerFrom = FQuat::Identity;  // Hacia dónde miraba al acabar la defensa: el contraataque gira desde ahí
	float ChaseAirRoom = 0.f;  // cm que le quedan por cruzar sin enemigo delante
	void StepBackFromBody(float DeltaSeconds);
	bool bDashStrikePending = false;  // El dash (contraataque o habilidad) termina en golpe
	forge::AttackAction PendingDashStrike;
	TObjectPtr<UAnimSequence> PendingDashAnim;
	const forge::AbilityDef* PendingDashAbility = nullptr;
	TWeakObjectPtr<AActor> CounterTarget;  // Enemigo esquivado a la perfección: destino del acercamiento
	int32 HitsDone = 0;  // Impactos ya resueltos de la acción en curso
	// Ventana de hitbox en curso: índice del impacto, puntos del arma del fotograma anterior y víctimas ya golpeadas.
	int32 HitboxIndex = -1;
	TArray<FVector> HitboxPrevPoints;
	TArray<TWeakObjectPtr<AActor>> HitboxVictims;
	TArray<TWeakObjectPtr<AActor>> HitboxPending;  // Tocados antes del fotograma de impacto (bHitOnContactFrame)
	bool bHitboxCounter = false;
	bool bDrawHitboxes = false;
	bool bAttackHeld = false;
	float AttackHeldTime = 0.f;
	enum class EAttackPress : uint8 { None, Started, Queued };  // El clic pulsado ya ha sacado su golpe, o espera turno
	EAttackPress AttackPress = EAttackPress::None;
	bool bStrikeHeld = false;    // Golpe detenido justo antes de llegar mientras se sigue pulsando
	TWeakObjectPtr<UAnimMontage> AttackMontage;
	static constexpr int32 BufferClick = -2;
	static constexpr int32 BufferUltimate = -3;
	int32 BufferedInput = -1;    // Ranura, BufferClick, BufferUltimate o -1
	double BufferedAt = 0.0;
	float TurnOffset = 0.f;      // Grados que el cuerpo aún no ha girado a la vista
	TArray<TWeakObjectPtr<AActor>> BrokenThisUse;  // Los ha roto la habilidad en curso: sus golpes siguientes no gastan la ruptura
	bool bQueuedLight = false;
	bool bChainingHit = false;
	double HitstopEndRealTime = 0.0;
	TArray<TWeakObjectPtr<AActor>> HitstopActors;
	float ShakeStrength = 0.f;
	float LastShakeStrength = 0.f;
	forge::CameraShake ShakeMotion;
	FVector2D ShakeAxis = FVector2D(0.0, 1.0);  // Hacia dónde iba el último golpe, en la pantalla
	uint64 ShakeAxisFrame = 0;
	FVector BaseSocketOffset = FVector::ZeroVector;
	bool bPanelVisible = false;

	// Efectos y sonidos
	FVector CameraKickOffset = FVector::ZeroVector;  // En ejes de la cámara
	float FovPunchLeft = 0.f;

	// Puesta en escena
	struct FGhost
	{
		UPoseableMeshComponent* Body = nullptr;     // Los guardan GhostBodies y GhostPaints
		UMaterialInstanceDynamic* Paint = nullptr;
		float Life = 0.f;
		float Left = 0.f;
		float Strength = 0.f;
	};
	TArray<FGhost> Ghosts;
	UPROPERTY() TArray<TObjectPtr<UPoseableMeshComponent>> GhostBodies;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> GhostPaints;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FramePaint;  // Fotograma de impacto
	TArray<TWeakObjectPtr<UPrimitiveComponent>> FrameParts;
	forge::DramaConfig DramaRules;
	forge::CameraTrack DramaCamera;
	forge::Staging SlowStage;
	forge::Beat DramaBeat = forge::Beat::Tap;
	uint64 DramaFrame = 0;
	double SlowStart = 0.0;
	bool bSlowing = false;
	bool bDodgeSlow = false;    // La cámara lenta en curso es la del esquive perfecto
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GrayPaint;  // El mundo sin color
	TArray<TWeakObjectPtr<UPrimitiveComponent>> GrayParts;       // Partes del jugador, que lo conservan
	float GrayWarmUp = 0.f;
	bool bFinisherStrike = false;
	bool bLeftForDash = false;  // Ya ha sonado y levantado polvo la salida del cruce
	float ChargeSparkTimer = 0.f;
	float DimLevel = 0.f;       // 0–1: la escena se apaga en el silencio del combo
	float FrameLeft = 0.f;
	float FrameTotal = 0.f;
	float GhostTimer = 0.f;
	int32 NextGhost = 0;
	float BaseFov = 90.f;
	float HurtGlow = 0.f;
	float FeelChargeDone = 0.f;    // Carga del golpe que está saliendo
	bool bChargeSounding = false;
	bool bChargeReady = false;
	float ChargeMoteTimer = 0.f;
	int32 WhooshesDone = 0;
	int32 FeelChain = 0;           // Golpes seguidos: sube el tono
	double LastFeelHit = -10.0;
	uint64 FeelFrame = 0;
	int32 FeelHitsThisFrame = 0;
	float AuraLevel = 0.f;
	float AuraPulse = 0.f;
	FLinearColor AuraTint = FLinearColor::White;
	TArray<FVector> TrailPoints;
	forge::Footfall Footfalls[2];
	UPROPERTY() TObjectPtr<UAudioComponent> ChargeSound;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AuraPaint;
	TWeakObjectPtr<AActor> LastHitTarget;
	double SessionStartRealTime = 0.0;

	// Armas y habilidades
	forge::WeaponFamily ActiveFamily = forge::WeaponFamily::Gauntlets;
	forge::Weapon ActiveWeapon;
	forge::Weapon GauntletWeapon;
	forge::Weapon SwordWeapon;
	forge::AbilityBook Abilities;
	forge::Cooldowns AbilityCooldowns;
	forge::Momentum MomentumMeter;
	forge::PassiveModifiers Passives;
	const forge::AbilityDef* CurrentAbility = nullptr;
	float StanceLeft = 0.f;
	bool bStanceAutoCounter = false;
	forge::AttackAction StanceCounter;
	const forge::AbilityDef* StanceAbility = nullptr;
	float UltimateLeft = 0.f;
	float SwapLeft = 0.f;
	forge::WeaponFamily SwapTo = forge::WeaponFamily::Sword;
	EForgeMenuTab MenuTab = EForgeMenuTab::None;
	FString MenuMessage;
	float MenuMessageLeft = 0.f;
	int32 LastHitKind = -1;  // -1 ninguno, 0 corte, 1 estocada (Versatilidad)
	bool bNoCooldowns = false;
	// Habilidad de mantener en curso: postura fija, inamovible, con menos daño recibido.
	bool bChanneling = false;
	float ChannelStepLeft = 0.f;   // cm que aún puede acercarse antes del primer puño
	forge::ChannelRun ChannelRunState;
	const forge::AbilityDef* ChannelAbility = nullptr;
	int32 ChannelRank = 1;
	int32 ChannelSlot = -1;        // Ranura que la mantiene (soltarla la acaba); -1 = consola, llega al final
	int32 LastPressedSlot = -1;
	float ChannelAnimTime = 0.f;   // Tiempo del bucle sin dar la vuelta (para casar cada puño con su golpe)
	float ChannelAnimRate = 1.f;
	TWeakObjectPtr<UAnimMontage> ChannelMontage;
	// Remate marcial: el Puño plantado que remata encadena el puño al suelo.
	bool bGroundFinisherPending = false;

	// Defensa
	forge::DefenseState Defense;
	bool bBlockHeld = false;
	float ParryPoseLeft = 0.f;
	bool bParryLanded = false;  // Desviado: el clic ya puede salir en contraataque
	TWeakObjectPtr<UAnimMontage> ParryMontage;
	float StaggerTimeLeft = 0.f;
	float SinceCombat = 1e6f;

	// Partida y subidas de nivel
	forge::AutosaveScheduler Autosave;
	double PlayedSeconds = 0.0;
	int64 SaveCount = 0;
	bool bSaveBlocked = false;   // La partida es de una versión posterior o no se pudo leer: no se sobrescribe
	bool bSaveReady = false;     // Ya se cargó (no guardar antes de BeginPlay)
	bool bLoadedSave = false;    // La sesión empezó con una partida cargada
	FString SavedWeaponFamily;   // Arma con la que se guardó (SetupWeapons la equipa)
	forge::PerSkill<int> WatchedLevels{};
	TArray<FLevelBanner> LevelBanners;
	FString SaveNoticeText;
	float SaveNoticeLeft = 0.f;

	// Recolección
	forge::ToolBelt GatherTools = forge::ToolBelt::starting();
	forge::GatherLog GatherTotals;
	forge::GatherRun GatherRunState;
	std::string GatherToolId;
	TWeakObjectPtr<AForgeResourceNode> GatherTarget;
	bool bGatherProcessing = false;
	float GatherElapsed = 0.f;
	float GatherMoveHeld = 0.f;
	float GatherFlashLeft = 0.f;
	bool bGatherFlashHit = false;

	// Fabricación y equipo
	forge::GearBag Gear;
	forge::Loadout Equipped;
	forge::LoadoutStats EquipStats;  // Lo que suma lo puesto con el arma activa
	forge::CraftLog CraftTotals;
	forge::SmithQuest SmithState;
	TWeakObjectPtr<AForgeSmith> ActiveSmith;
	forge::CraftRun CraftRunState;
	const forge::RecipeDef* CraftRecipe = nullptr;
	std::string CraftSupplement;
	TWeakObjectPtr<AForgeStation> ActiveStation;
	int32 CraftDone = 0;  // Unidades terminadas del lote
	float CraftElapsed = 0.f;

	// Inventario, comercio y conjuntos
	forge::InventoryConfig InventorySettings;
	forge::TradeConfig TradeSettings;
	forge::RecoveryConfig RecoverySettings;
	forge::RecoveryState Recovery;
	std::string UsingItem;  // Lo que se está tomando (o lo último)
	forge::Supplies SupplyStock;
	forge::TradeState Trade;
	forge::PresetList Presets{};
	TWeakObjectPtr<AForgeCounter> ActiveCounter;
	int32 PendingPreset = -1;  // Conjunto al que se está cambiando; -1 = solo el arma
	int32 LastPreset = -1;
	float DrinkLeft = 0.f;

	// Muerte, salida y bolsa
	forge::Expedition Expedition;
	FVector SafePoint = FVector::ZeroVector;
	FRotator SafeRotation = FRotator::ZeroRotator;
	FVector DungeonEntry = FVector::ZeroVector;
	FVector BossDoor = FVector::ZeroVector;
	float DungeonEntryYaw = 0.f;
	float BossDoorYaw = 0.f;
	forge::DungeonRun DungeonState;
	forge::DungeonRewardConfig DungeonRewards;
	double BossStartTime = 0.0;  // Tiempo de sesión en el que empezó el combate con el jefe
	TWeakObjectPtr<AForgeDungeon> DungeonActor;
	forge::RespawnPlace PendingRespawn = forge::RespawnPlace::SafePoint;
	float DeathTimeLeft = 0.f;
	float DeathPose = 0.f;
	TArray<FString> DeathSummary;
	TWeakObjectPtr<AForgeLootBag> BagActor;
	bool bExitHeld = false;
	float ExitHeldTime = 0.f;
};
