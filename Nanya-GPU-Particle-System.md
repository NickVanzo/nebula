# Nanya — The GPU Particle Spawn Path in KNT Effects

*A technical reference for the Glacier-engine "Nanya" effect-spawning subsystem as used by the KNT project.*

> Generated 2026-06-15. All code in this document is quoted **verbatim** from the depot at
> `D:\p4\PRJ_KNT\trunk`. KNT gameplay/effect code lives under `code\src\knt\…`; the engine-side
> particle code lives in the Glacier engine depot under `Glacier\code\src\runtime\render\…`.

---

## 1. TL;DR

**"Nanya" is IO Interactive's codename for the Glacier *GPU Particle System*.** In the KNT effects
code it shows up as a second, **imperative ("push") spawn path** that runs side-by-side with the
older **"classic" ("pull") CPU-particle path**.

* **Classic path** — an emitter registers a *source context* with a provider, gameplay *appends
  transforms* to that context, and the particle system *pulls* them out later. Deferred, data-driven.
* **Nanya path** — a GPU emitter registers *itself* with the same provider, and gameplay *triggers it
  directly* (`emitter->Trigger(transform)`) the instant an impact happens. Immediate, imperative.

Both paths share one interface (`IParticleEmitterSourcesProvider`) and the same concrete provider
classes. Which path runs is decided by **which emitter entity class is used** — `ZParticleEmitterEntity`
(GPU / "Nanya") calls the Nanya registration; `ZParticleEmitterBaseEntity` (CPU / classic) calls the
classic registration. There is **no boolean "is-Nanya" flag** — the entity class *is* the switch.

```
                       IParticleEmitterSourcesProvider  (one interface, two contracts)
                         |                                   |
       CLASSIC (CPU, pull)                          NANYA (GPU, push)
       RegisterContext(ctx) ──► m_emitterContexts    RegisterNanyaEmitter(this) ──► m_nanyaEmitters
       AddImpactEffect(xform)► ctx.AddSource(xform)   NanyaTriggerSpawn(xform) ──► emitter->Trigger(xform)
       particle system ──► GetSources(idx)  (pull)    GPU particle manager spawns NOW (push)
```

---

## 2. What "Nanya" actually is

The name is not invented for this document — it is baked into the engine. The GPU particle emitter
entity is literally categorized as **"Nanya"** and its help text spells out that Nanya *is* the GPU
particle system:

```cpp
// Glacier\code\src\runtime\render\entity\particles\particleemitterentity.h:20
class ___RUNTIME_RENDER_API ZParticleEmitterEntity : public ZEntityImpl
{
    PROPERTY(CATEGORY("Nanya") HELPTEXT("Creates new particles in Nanya (GPU Particle System)"))
    ...
};
```

So, two complementary meanings of "Nanya" that you will see in the codebase:

1. **The system** — *Nanya = the Glacier GPU particle system* (as opposed to the legacy CPU particle
   system). `ZParticleEmitterEntity` is a Nanya emitter; its triggering goes through
   `GetGPUParticleManagerInterface()`.
2. **The KNT spawn path** — in the KNT effects code, the `Nanya*` providers, the `NanyaTriggerSpawn`
   methods, and the `CATEGORY("Nanya Source Providers")` property banks are the wiring that lets
   gameplay impacts fire those GPU emitters imperatively.

> **Origin note.** Nothing in the synced tree documents *why* the codename is "Nanya" (no TODO/HACK
> comment, no author attribution). The only naming hints in code are the `CATEGORY("Nanya")` label,
> the `CATEGORY("Nanya Source Providers")` banks, and the `// Nanya` separator comments in the call
> sites. Treat "Nanya" as a stable internal alias for "GPU particle system."

---

## 3. The core abstraction: `IParticleEmitterSourcesProvider`

Both paths are exposed through a single component interface. Note that it declares **both**
registration entry points as first-class pure virtuals — classic (`RegisterContext` / `GetSources`)
*and* Nanya (`RegisterNanyaEmitter`):

```cpp
// Glacier\code\src\runtime\render\entity\iparticleemittersourcesprovider.h:13
class IParticleEmitterSourcesProvider : public IComponentInterface
{
    REGISTERCLASS;
public:
    virtual bool                                IsEnabled() const = 0;
    virtual ZParticleEmitterSourceContext&      GetSources(uint32 nEmitterIndex) = 0;
    virtual uint32                              RegisterContext(ZParticleEmitterSourceContext& rContext) = 0;
    virtual void                                RegisterNanyaEmitter(ZParticleEmitterEntity* pEmitter) = 0;
    virtual void                                OnParticlesSpawned(const uint32 nEmitterIndex, const uint32 nSourceIndex, SParticle* pParticles, const uint32 nParticleCount) = 0;
};
```

The classic payload type, `ZParticleEmitterSourceContext`, is **not** defined here — it lives in the
sibling header `particleemittersourcesprovidertypes.h`. Conceptually it is *"an emitter plus an array
of source transforms,"* with an `AddSource(SMatrixArg)` method:

```cpp
// Glacier\code\src\runtime\render\entity\particleemittersourcesprovidertypes.h:35 (paraphrased shape)
class ZParticleEmitterSourceContext
{
    // owning emitter id + TArray<SParticleEmitterSourceContextEntry> m_aSources
    uint32 AddSource(const SMatrixArg& transform);   // returns the new source index
    // NOTE: m_aSources is cleared each frame by ZParticleManager::ParticleUpdateWorker
};
```

A given provider implementation typically supports **one** contract and stubs the other. The KNT
*impact* providers implement Nanya for real; the *trace* and *emission* providers stub it out (§9).

---

## 4. The activation mechanism — how an emitter "becomes Nanya"

This is the single most important — and most easily misunderstood — part of the system, so it is worth
stating precisely:

> An emitter takes the Nanya path **if and only if** it is an instance of the GPU emitter class
> `ZParticleEmitterEntity` **and** its `m_sourcesProvider` property is wired to a non-null provider.
> There is **no** `bNanya`/`useNanya` toggle. The discriminator is the **entity class**.

Both emitter classes carry the *same* design-only property:

```cpp
// Glacier\code\src\runtime\render\entity\particles\particleemitterentity.h:102      (GPU / Nanya)
// Glacier\code\src\runtime\render\entity\particleemitterbaseentity.h:151            (CPU / classic)
TEntityRef<IParticleEmitterSourcesProvider> m_sourcesProvider;
    PROPERTY(INIT() DESIGNONLY CATEGORY("Emission Settings") DISPLAYNAME("Sources Provider")
             HELPTEXT("A provider that delivers a list of transforms that replaces the transforms provided by the connected emitter sources"))
```

The fork happens in each class's `PostInitMainThread()`. Same null-guard, **different method call**:

```cpp
// NANYA (GPU): Glacier\code\src\runtime\render\entity\particles\particleemitterentity.cpp:45
void ZParticleEmitterEntity::PostInitMainThread()
{
    ZEntityImpl::PostInitMainThread();

    if (m_sourcesProvider != nullptr)
    {
        m_sourcesProvider->RegisterNanyaEmitter(this);          // TODO: nobody deregisters??
    }
    ...
}
```

```cpp
// CLASSIC (CPU): Glacier\code\src\runtime\render\entity\particleemitterbaseentity.cpp:192
void ZParticleEmitterBaseEntity::PostInitMainThread()
{
    ZRenderableEntity::PostInitMainThread();
    ...
    if (m_sourcesProvider != nullptr)
    {
        ZParticleEmitterSourceContext source(GetID());
        m_nRegisteredSourceProviderIndex = m_sourcesProvider->RegisterContext(source);
    }
}
```

* The **Nanya** emitter hands *itself* to the provider (`RegisterNanyaEmitter(this)`) so it can be
  triggered later.
* The **classic** emitter hands the provider a fresh *source context* (`RegisterContext(source)`) and
  caches the returned index in `m_nRegisteredSourceProviderIndex` so the particle system can later pull
  from it via `GetSources`.

> ⚠️ **Stale comment.** A comment in the KNT provider (§5) says registration happens "from
> `ZParticleEmitterBaseEntity::Init()`." That is out of date — it actually happens in
> **`PostInitMainThread()`** (`particleemitterbaseentity.cpp:213`). `Init()` does no provider
> registration.

---

## 5. A Nanya-capable provider: `ZProjectileImpactEffectSourcesProvider`

This is the provider that the projectile impact pipeline uses. It implements **both** contracts. Note
the two storage members: `m_emitterContexts` (classic) and `m_nanyaEmitters` (Nanya):

```cpp
// code\src\knt\effects\projectiles\projectile_impact_effect_sources_provider.h:8
class ZProjectileImpactEffectSourcesProvider : public ZEntityImpl, public IParticleEmitterSourcesProvider
{
    PROPERTY(CATEGORY("Effects") DISPLAYNAME("Knt.Effects.ProjectileImpactEffectSourcesProvider"))
    REGISTERENTITY(ZProjectileImpactEffectSourcesProvider)

public:
    ZProjectileImpactEffectSourcesProvider(ZComponentCreateInfo& Info);

    virtual bool IsEnabled() const final override;
    virtual uint32 RegisterContext(ZParticleEmitterSourceContext& context) final override;
    virtual void RegisterNanyaEmitter(ZParticleEmitterEntity* pEmitter) final override;
    virtual ZParticleEmitterSourceContext& GetSources(uint32 emitterIndex) final override;
    virtual void OnParticlesSpawned(const uint32 emitterIndex, const uint32 sourceIndex, SParticle* particles, const uint32 particleCount) final override{}

    void AddImpactEffect(SMatrixArg transform);

    void NanyaTriggerSpawn(SMatrixArg transform);

private:
    TArray<ZParticleEmitterSourceContext> m_emitterContexts;                // Note: Contexts are never removed, only added
    TArray< TEntityRef<ZParticleEmitterEntity> > m_nanyaEmitters;
};
```

And the implementations — the two paths side by side in one file:

```cpp
// code\src\knt\effects\projectiles\projectile_impact_effect_sources_provider.cpp:16
// called from ZParticleEmitterBaseEntity::Init(). TODO: Nobody deregisters?? What happens during editing?
uint32 ZProjectileImpactEffectSourcesProvider::RegisterContext(ZParticleEmitterSourceContext& context)
{
    m_emitterContexts.PushBack(context);
    return m_emitterContexts.Size() - 1;
}

void ZProjectileImpactEffectSourcesProvider::RegisterNanyaEmitter(ZParticleEmitterEntity* pEmitter)
{
    m_nanyaEmitters.PushBack(pEmitter->GetID());
}


ZParticleEmitterSourceContext& ZProjectileImpactEffectSourcesProvider::GetSources(uint32 emitterIndex)
{
    GPW_ASSERT(emitterIndex < m_emitterContexts.Size());
    return m_emitterContexts[emitterIndex];
}


// For each registered SourceContext add a SParticleEmitterSourceContextEntry with transform
// ZParticleEmitterSourceContext is basically an emitter with an array of sources
void ZProjectileImpactEffectSourcesProvider::AddImpactEffect(SMatrixArg transform)
{
    for (ZParticleEmitterSourceContext& context : m_emitterContexts)
    {
        context.AddSource(transform);
    }
}


void ZProjectileImpactEffectSourcesProvider::NanyaTriggerSpawn(SMatrixArg transform)
{
    for (TEntityRef<ZParticleEmitterEntity>& emitter : m_nanyaEmitters)
    {
        if (!emitter.IsNull())
        {
            emitter->Trigger(transform);
        }
    }
}
```

Read these two methods as a matched pair:

| | Classic | Nanya |
|---|---|---|
| Register | `RegisterContext` → stores a **context**, returns its index | `RegisterNanyaEmitter` → stores the **emitter's id** |
| Storage | `TArray<ZParticleEmitterSourceContext> m_emitterContexts` | `TArray<TEntityRef<ZParticleEmitterEntity>> m_nanyaEmitters` |
| Spawn | `AddImpactEffect` → `context.AddSource(xform)` (queues a source) | `NanyaTriggerSpawn` → `emitter->Trigger(xform)` (fires now) |
| Consumption | particle system **pulls** via `GetSources` later | nothing to pull — already spawned |
| Null-safety | index `GPW_ASSERT` in `GetSources` | `TEntityRef::IsNull()` check before each `Trigger` |

---

## 6. The imperative fire: `ZParticleEmitterEntity::Trigger`

`NanyaTriggerSpawn` ultimately calls `Trigger` on each registered GPU emitter. That is the bridge into
the GPU particle manager:

```cpp
// Glacier\code\src\runtime\render\entity\particles\particleemitterentity.cpp:162
void ZParticleEmitterEntity::Trigger(SMatrixArg mtxTransform)
{
    SQV sqv = SQV(mtxTransform);
    SQuatPos transform = SQuatPos::FromSQV(sqv);
    GetGPUParticleManagerInterface()->TriggerSourceProvidedEmitter(this, &transform);
}
```

The declaration carries the intent in a comment — *"For sourceprovider support"*
(`particleemitterentity.h:72`). Crucially, **the classic base class `ZParticleEmitterBaseEntity` has
no `Trigger` method at all** — confirming that `Trigger`/imperative spawning is a Nanya-only concept.
The classic path is purely pull-driven through `GetSources`.

---

## 7. Authoring data: the effect definition and its "Nanya Source Providers"

Gameplay does not call providers directly by name — it reads them off an *effect definition* entity.
`ZProjectileImpactEffectDefinition` exposes **two parallel banks** of provider references: a classic
`CATEGORY("Source Providers")` bank and a `CATEGORY("Nanya Source Providers")` bank. Each bank has one
slot per impact **direction**:

```cpp
// code\src\knt\effects\projectiles\projectile_impact_effect_definition.h:21
    TInterfaceRef<ZProjectileImpactEffectSourcesProvider>   m_projectileDirectionSourceProvider;            PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Source Providers") DISPLAYNAME("Projectile Direction Source Provider") HELPTEXT("Source provider to use for emitters that spawn in the projectile direction.") CONSTAFTERSTART)
    TInterfaceRef<ZProjectileImpactEffectSourcesProvider>   m_inverseProjectileDirectionSourceProvider;     PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Source Providers") DISPLAYNAME("Inverse Projectile Direction Source Provider") HELPTEXT("Source provider to use for emitters that spawn in the inverse projectile direction.") CONSTAFTERSTART)
    TInterfaceRef<ZProjectileImpactEffectSourcesProvider>   m_reflectedProjectileDirectionSourceProvider;   PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Source Providers") DISPLAYNAME("Reflected Projectile Direction Source Provider") HELPTEXT("Source provider to use for emitters that spawn in the reflected projectile direction.") CONSTAFTERSTART)
    TInterfaceRef<ZProjectileImpactEffectSourcesProvider>   m_surfaceNormalDirectionSourceProvider;         PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Source Providers") DISPLAYNAME("Surface Normal Source Provider") HELPTEXT("Source provider to use for emitters that spawn in the surface normal direction.") CONSTAFTERSTART)

    TInterfaceRef<ZProjectileImpactEffectSourcesProvider>   m_nanyaProjectileDirectionSourceProvider;           PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Nanya Source Providers") DISPLAYNAME("Nanya Projectile Direction Source Provider") HELPTEXT("Source provider to use for emitters that spawn in the projectile direction.") CONSTAFTERSTART)
    TInterfaceRef<ZProjectileImpactEffectSourcesProvider>   m_nanyaInverseProjectileDirectionSourceProvider;    PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Nanya Source Providers") DISPLAYNAME("Nanya Inverse Projectile Direction Source Provider") HELPTEXT("Source provider to use for emitters that spawn in the inverse projectile direction.") CONSTAFTERSTART)
    TInterfaceRef<ZProjectileImpactEffectSourcesProvider>   m_nanyaReflectedProjectileDirectionSourceProvider;  PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Nanya Source Providers") DISPLAYNAME("Nanya Reflected Projectile Direction Source Provider") HELPTEXT("Source provider to use for emitters that spawn in the reflected projectile direction.") CONSTAFTERSTART)
    TInterfaceRef<ZProjectileImpactEffectSourcesProvider>   m_nanyaSurfaceNormalDirectionSourceProvider;        PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Nanya Source Providers") DISPLAYNAME("Nanya Surface Normal Source Provider") HELPTEXT("Source provider to use for emitters that spawn in the surface normal direction.") CONSTAFTERSTART)
```

Key things to read off this:

* **Four directions** — *projectile direction*, *inverse projectile direction*, *reflected direction*,
  *surface normal*. Each has a classic slot and a Nanya slot.
* **`CONSTAFTERSTART`** — these references are fixed once the entity starts; you wire them at author
  time, not at runtime.
* **`CHANGEHANDLER("UpdateMessageBoard")`** — assigning any provider slot calls
  `ZProjectileImpactEffectDefinition::UpdateMessageBoard()`, the property-change handler that refreshes
  the definition's registration so the manager observes the change. *(Its body is hand-written
  elsewhere and is not reproduced here; do not assume specifics beyond "it re-syncs on change.")*

> **This is the activation surface for content authors.** Wiring a slot in the **Nanya Source Providers**
> category to a provider entity enables the imperative GPU spawn for that direction. Leave it null and
> that direction is silently skipped at trigger time (see the null guards in §8). The classic and Nanya
> banks are independent — a definition may populate any subset of the eight slots.

These properties are reflected through the auto-generated `knt.effects.properties.cpp`. For example
the registration for `m_nanyaProjectileDirectionSourceProvider` (string name + hashed id +
`UpdateMessageBoard` set-callback):

```cpp
// code\src\knt\effects\knt.effects.properties.cpp:1047 (auto-generated — do not edit)
PROPERTYNAME_STR("m_nanyaProjectileDirectionSourceProvider", 0x18e4509c),
{
     &TTypeID< TInterfaceRef< ZProjectileImpactEffectSourcesProvider > >::id,
     (ptrdiff_t)property_offset(ZProjectileImpactEffectDefinition,m_nanyaProjectileDirectionSourceProvider),
     E_CONST_AFTER_START,
     &PropertySetCallback< ZProjectileImpactEffectDefinition, ZProjectileImpactEffectDefinition,
         (ptrdiff_t)property_offset(ZProjectileImpactEffectDefinition,m_nanyaProjectileDirectionSourceProvider),
         TInterfaceRef< ZProjectileImpactEffectSourcesProvider >,
         &ZProjectileImpactEffectDefinition::UpdateMessageBoard >, 0 NOGAMERELEASE_ONLY(,0)
}
```

The four Nanya hashes, for grepping: `0x18e4509c` (projectile dir), `0x344f93b2` (inverse),
`0xcd8c3969` (reflected), `0x6b50dbf6` (surface normal).

---

## 8. The consumer: `ZProjectileEffectManager::TriggerImpactEffects`

`ZProjectileEffectManager` is a per-frame manager. Its `FrameUpdate` queries projectile hits since the
last frame, filters them (e.g. player/untargetable-humanoid impacts are skipped), resolves a material
descriptor → impact-effect definition, optionally spawns a decal, and then dispatches **criteria-first**:
if the definition implements `ZImpactCriteriaEffectDefinition` it triggers one effect per matching
criterion leaf, otherwise it falls back to the plain definition:

```cpp
// code\src\knt\effects\projectiles\projectile_effect_manager.cpp:417 (inside FrameUpdate)
    // Determine the impact effect(s) to trigger
    TEntityRef<ZProjectileImpactEffectDefinition> impactEffectDefinition = GetImpactEffectDefinition(materialDescriptor);
    TInterfaceRef<ZImpactCriteriaEffectDefinition> impactCriteria = impactEffectDefinition.QueryInterface<ZImpactCriteriaEffectDefinition>();
    bool atLeastOneCriteriaIsValid = false;
    if (impactCriteria != nullptr)
    {
        if (projectileImpact != effectsOutput.m_allFirearmProjectileEmissions.End())
        {
            // Traverse through all the conditions looking for the valid effects to trigger.
            // One possible effect per condition leaf.
            for (auto& criteria : impactCriteria->m_conditions)
            {
                if (auto criterionImpactEffectDefinition = criteria->Evaluate(*projectileImpact))
                {
                    TriggerImpactEffects(impact, criterionImpactEffectDefinition);
                    atLeastOneCriteriaIsValid = true;
                }
            }
        }
    }

    // If no criteria was valid fall back to the normal execution behavior
    if (!atLeastOneCriteriaIsValid && impactEffectDefinition != nullptr)
    {
        TriggerImpactEffects(impact, impactEffectDefinition);
    }
```

All roads lead to `TriggerImpactEffects`, which is where **both** the classic and Nanya banks are
fired. It computes three base vectors, derives four transforms, and walks the providers:

```cpp
// code\src\knt\effects\projectiles\projectile_effect_manager.cpp:502
void ZProjectileEffectManager::TriggerImpactEffects(const SProjectileHitQueryResult& in_impact, const TInterfaceRef<ZProjectileImpactEffectDefinition>& in_impactEffect)
{
    // Validate that the impact effect has been properly registered
    GPW_ASSERT_TRACE(m_projectileImpactEffects.Contains(in_impactEffect), "Projectile Effect Manager",
                     "Invalid attempt to trigger an impact effect for an unregistered impact effect definition.");


    // Get the vectors needed for source provider transforms
    const float4 projectileDirection = in_impact.m_projectileState.GetDirection().Normalize3();
    const float4 surfaceNormal = in_impact.m_collisionNormal.Normalize3();
    const float4 reflection = VectorReflect3(projectileDirection, surfaceNormal);

    // Trigger impact effects using the different source providers
    if (in_impactEffect->m_projectileDirectionSourceProvider != nullptr)
    {
        in_impactEffect->m_projectileDirectionSourceProvider->AddImpactEffect(CreateEffectTransform(in_impact.m_collisionPosition, projectileDirection));
    }
    if (in_impactEffect->m_inverseProjectileDirectionSourceProvider != nullptr)
    {
        in_impactEffect->m_inverseProjectileDirectionSourceProvider->AddImpactEffect(CreateEffectTransform(in_impact.m_collisionPosition, -projectileDirection));
    }
    if (in_impactEffect->m_surfaceNormalDirectionSourceProvider != nullptr)
    {
        in_impactEffect->m_surfaceNormalDirectionSourceProvider->AddImpactEffect(CreateEffectTransform(in_impact.m_collisionPosition, surfaceNormal));
    }
    if (in_impactEffect->m_reflectedProjectileDirectionSourceProvider != nullptr)
    {
        in_impactEffect->m_reflectedProjectileDirectionSourceProvider->AddImpactEffect(CreateEffectTransform(in_impact.m_collisionPosition, reflection));
    }

    // Nanya
    if (in_impactEffect->m_nanyaProjectileDirectionSourceProvider != nullptr)
    {
        in_impactEffect->m_nanyaProjectileDirectionSourceProvider->NanyaTriggerSpawn(CreateEffectTransform(in_impact.m_collisionPosition, projectileDirection));
    }
    if (in_impactEffect->m_nanyaInverseProjectileDirectionSourceProvider != nullptr)
    {
        in_impactEffect->m_nanyaInverseProjectileDirectionSourceProvider->NanyaTriggerSpawn(CreateEffectTransform(in_impact.m_collisionPosition, -projectileDirection));
    }
    if (in_impactEffect->m_nanyaSurfaceNormalDirectionSourceProvider != nullptr)
    {
        in_impactEffect->m_nanyaSurfaceNormalDirectionSourceProvider->NanyaTriggerSpawn(CreateEffectTransform(in_impact.m_collisionPosition, surfaceNormal));
    }
    if (in_impactEffect->m_nanyaReflectedProjectileDirectionSourceProvider != nullptr)
    {
        in_impactEffect->m_nanyaReflectedProjectileDirectionSourceProvider->NanyaTriggerSpawn(CreateEffectTransform(in_impact.m_collisionPosition, reflection));
    }
}
```

The classic block (`AddImpactEffect`) and the Nanya block (`NanyaTriggerSpawn`, under the literal
`// Nanya` comment) receive **identical transforms** for each direction. The only difference is the
verb: queue-a-source vs. fire-now.

### 8.1 `CreateEffectTransform` — building the spawn matrix

Each direction is turned into a world matrix by a file-local helper. Note the deliberate **direction
negation** and the up-vector fallback to avoid a degenerate look-to basis when the direction is nearly
vertical:

```cpp
// code\src\knt\effects\projectiles\projectile_effect_manager.cpp:89
SMatrix CreateEffectTransform(float4arg in_position, float4arg in_direction)
{
    // Impulses for particle effects are generated in the opposite direction to
    // eye dir so the negated direction is used here.
    const SMatrix worldTransform = ZMath::Abs(WVectorDot3(in_direction, WLoadUp()).ToFloat()) < 0.5f ?
        MatrixLookTo43_RenderCameraSpace(in_position, -in_direction, WLoadUp()) :
        MatrixLookTo43_RenderCameraSpace(in_position, -in_direction, WLoadForward());
    return worldTransform;
}
```

> ⚠️ Because the direction is **negated**, the matrix handed to the providers faces *opposite* the
> vector named at the call site. The `m_nanyaProjectileDirectionSourceProvider` transform actually
> looks along `-projectileDirection`. This is intentional (impulses point back toward the shooter), but
> it is easy to misread when authoring effects.

The reflected direction comes from `VectorReflect3(projectileDirection, surfaceNormal)` — a standard
reflection of the incoming ray about the surface normal.

---

## 9. The other projectile providers: trace & emission (classic-only)

Three sibling providers live next to the impact provider, but **only the impact provider implements
Nanya**. The trace and emission providers satisfy the interface's `RegisterNanyaEmitter` virtual with an
**empty inline body** and have no `NanyaTriggerSpawn` and no `m_nanyaEmitters`:

```cpp
// code\src\knt\effects\projectiles\projectile_trace_effect_sources_provider.h:14
    virtual bool IsEnabled() const final override;
    virtual uint32 RegisterContext(ZParticleEmitterSourceContext& context) final override;
    virtual void RegisterNanyaEmitter(ZParticleEmitterEntity* pEmitter)  final override {}   // <-- no-op stub
    virtual ZParticleEmitterSourceContext& GetSources(uint32 emitterIndex) final override;
    virtual void OnParticlesSpawned(const uint32 emitterIndex, const uint32 sourceIndex, SParticle* particles, const uint32 particleCount) final override;
```

> ⚠️ **Silent drop.** If a Nanya (GPU) emitter is ever wired with its `m_sourcesProvider` pointing at a
> *trace* or *emission* provider, `RegisterNanyaEmitter` does nothing — the emitter registers into a
> no-op and will never fire. There is no warning or assert. Symptom: *"the effect just never plays."*

What trace and emission *do* (both classic / pull):

* **Emission** (`ZProjectileEmissionEffectSourcesProvider`) — **continuous**. `AddEmissionEffect` simply
  calls `AddSource` on each registered context; it is meant to be called repeatedly (e.g. every frame
  while a projectile is in flight) to emit from the moving position. Its `OnParticlesSpawned` is empty.

  ```cpp
  // code\src\knt\effects\projectiles\projectile_emission_effect_sources_provider.cpp:27
  void ZProjectileEmissionEffectSourcesProvider::AddEmissionEffect(SMatrixArg transform)
  {
      for (ZParticleEmitterSourceContext& context : m_emitterContexts)
      {
          context.AddSource(transform);
      }
  }
  ```

* **Trace** (`ZProjectileTraceEffectSourcesProvider`) — **one-shot, arrival-based**. It stores a
  per-source *target position* alongside each context, then in `OnParticlesSpawned` rewrites each
  spawned particle's velocity and time-to-live so it flies to the target at a configured `m_speed` and
  dies on arrival (particles spawned already at the target are killed immediately):

  ```cpp
  // code\src\knt\effects\projectiles\projectile_trace_effect_sources_provider.cpp:29
  void ZProjectileTraceEffectSourcesProvider::OnParticlesSpawned(const uint32 emitterIndex, const uint32 sourceIndex, SParticle* particles, const uint32 particleCount)
  {
      GPW_ASSERT(emitterIndex < m_sourceData.Size());
      const SSourceData& sourceData = m_sourceData[emitterIndex];

      GPW_ASSERT(sourceIndex < sourceData.m_targetPositions.Size());
      const float4& targetPosition = sourceData.m_targetPositions[sourceIndex];

      for (uint32 i = 0; i < particleCount; ++i)
      {
          // Determine the distance to target
          const float4 toTarget = targetPosition - WLoad(particles[i].m_vPosition);
          const float32 distanceToTarget = toTarget.Length3().ToFloat();
          if (distanceToTarget > C_EPSILON)
          {
              // Set velocity and time to live based on desired speed and distance
              const float4 velocity = toTarget * m_speed / distanceToTarget;
              WStore(particles[i].m_vVelocity, velocity);
              particles[i].m_fOneOverTimeToLive = m_speed / distanceToTarget;
          }
          else
          {
              // If the particle spawns at the target position then kill it immediately
              particles[i].m_fTimeAliveNormalized = 1.0f;
          }
      }
  }
  ```

This contrast is useful: it shows that the classic path has rich, frame-coupled per-particle hooks
(`OnParticlesSpawned`) that the Nanya path bypasses entirely — Nanya just triggers the GPU emitter and
lets the GPU system own the particles' lifetime.

---

## 10. Close-combat reuses the exact same pattern

Melee impact VFX use a near-identical Nanya wiring, proving this is a cross-cutting pattern, not a
projectile-only hack. The provider is `ZCloseCombatImpactEffectSourcesProvider`:

```cpp
// code\src\knt\gameplayworld.logic\entities\effects\closecombat_impacteffectsourcesprovider.h:9
class ZCloseCombatImpactEffectSourcesProvider : public ZEntityImpl, public IParticleEmitterSourcesProvider
{
    PROPERTY(CATEGORY("Effects") DISPLAYNAME("Knt.Effects.CloseCombatImpactEffectSourcesProvider"))
    REGISTERENTITY(ZCloseCombatImpactEffectSourcesProvider)

public:
    ZCloseCombatImpactEffectSourcesProvider(ZComponentCreateInfo& io_componentCreateInfo) : ZEntityImpl(io_componentCreateInfo) {}

    virtual bool IsEnabled() const final override;
    virtual uint32 RegisterContext(ZParticleEmitterSourceContext& in_context) final override;
    virtual void RegisterNanyaEmitter(ZParticleEmitterEntity* in_emitter)  final override;
    virtual ZParticleEmitterSourceContext& GetSources(uint32 in_emitterIndex) final override;
    virtual void OnParticlesSpawned(const uint32 in_emitterIndex,
                                    const uint32 in_sourceIndex,
                                    SParticle* io_particles,
                                    const uint32 in_particleCount) final override {}

    void AddEffect(SMatrixArg in_transform);
    void NanyaTriggerSpawn(SMatrixArg in_transform);

private:
    TArray<ZParticleEmitterSourceContext> m_emitterContexts;
    TArray<TEntityRef<ZParticleEmitterEntity> > m_nanyaEmitters;
};
```

The Nanya methods are byte-for-byte the same idea as the projectile provider (the only naming
divergence: the classic adder is `AddEffect` here vs `AddImpactEffect` on the projectile provider):

```cpp
// code\src\knt\gameplayworld.logic\entities\effects\closecombat_impacteffectsourcesprovider.cpp:18
void ZCloseCombatImpactEffectSourcesProvider::RegisterNanyaEmitter(ZParticleEmitterEntity* in_emitter)
{
    m_nanyaEmitters.PushBack(in_emitter->GetID());
}
...
void ZCloseCombatImpactEffectSourcesProvider::NanyaTriggerSpawn(SMatrixArg in_transform)
{
    for (const TEntityRef<ZParticleEmitterEntity>& emitter : m_nanyaEmitters)
    {
        if (emitter.IsNull())
            continue;

        emitter->Trigger(in_transform);
    }
}
```

The definition `ZCloseCombatImpactEffectDefinition` again has a dedicated `CATEGORY("Nanya Source
Providers")` bank — but **three** directions, not four (no *reflected* variant for melee):

```cpp
// code\src\knt\gameplayworld.logic\entities\effects\closecombat_impacteffectdefinition.h:33
    TInterfaceRef<ZCloseCombatImpactEffectSourcesProvider> m_nanyaImpactDirectionSourceProvider;
    PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Nanya Source Providers") DISPLAYNAME("Nanya Impact Direction Source Provider")
             HELPTEXT("Source provider to use for emitters that spawn in the impact's direction.") CONSTAFTERSTART)
    TInterfaceRef<ZCloseCombatImpactEffectSourcesProvider> m_nanyaInverseImpactDirectionSourceProvider;
    PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Nanya Source Providers") DISPLAYNAME("Nanya Inverse Impact Direction Source Provider")
             HELPTEXT("Source provider to use for emitters that spawn in the inverse impact's direction.") CONSTAFTERSTART)
    TInterfaceRef<ZCloseCombatImpactEffectSourcesProvider> m_nanyaSurfaceNormalDirectionSourceProvider;
    PROPERTY(INIT() CHANGEHANDLER("UpdateMessageBoard") CATEGORY("Nanya Source Providers") DISPLAYNAME("Nanya Surface Normal Source Provider")
             HELPTEXT("Source provider to use for emitters that spawn in the surface normal direction.") CONSTAFTERSTART)
```

The driver is a gameplay-output system. `ZOutputPropagatorSystem_CloseCombatImpactEffects::Run` walks
successful / blocked / lethal melee impacts, classifies each into an effect-definition type, and calls
`TryAddEffect`, which fires the two banks exactly like the projectile manager — deriving direction from
the melee hit data (`m_impactPosition`, `m_impactDirection`, `m_impactNormal`) instead of projectile
state:

```cpp
// code\src\knt\gameplayworld.logic\systems\output_propagation\outputpropagatorsystem_closecombatimpacteffects.cpp:76 (inside TryAddEffect)
    const float4& impactPosition = in_impactEffectData.m_impactPosition;
    const float4& impactDirection = in_impactEffectData.m_impactDirection;
    const float4& impactNormal = in_impactEffectData.m_impactNormal;

    if (!effectDefinition->m_impactTransformSourcesProvider.IsNull())
    {
        effectDefinition->m_impactTransformSourcesProvider->AddEffect(CreateEffectTransform(impactPosition, impactDirection));
    }
    // ... (m_impactDirectionSourceProvider, m_inverseImpactDirectionSourceProvider, m_surfaceNormalDirectionSourceProvider — classic AddEffect)

    // Nanya
    if (!effectDefinition->m_nanyaImpactDirectionSourceProvider.IsNull())
    {
        effectDefinition->m_nanyaImpactDirectionSourceProvider->NanyaTriggerSpawn(CreateEffectTransform(impactPosition, impactDirection));
    }
    if (!effectDefinition->m_nanyaInverseImpactDirectionSourceProvider.IsNull())
    {
        effectDefinition->m_nanyaInverseImpactDirectionSourceProvider->NanyaTriggerSpawn(CreateEffectTransform(impactPosition, -impactDirection));
    }
    if (!effectDefinition->m_nanyaSurfaceNormalDirectionSourceProvider.IsNull())
    {
        effectDefinition->m_nanyaSurfaceNormalDirectionSourceProvider->NanyaTriggerSpawn(CreateEffectTransform(impactPosition, impactNormal));
    }
```

Close-combat even uses an identical `CreateEffectTransform` helper (same negate-and-look-to logic) —
only the position/direction *inputs* differ from projectiles.

---

## 11. End-to-end: what happens when a bullet hits a wall

Putting the whole Nanya path together, in order:

1. **Author time.** A designer builds a `ZProjectileImpactEffectDefinition` for a material and wires its
   *Nanya Projectile Direction Source Provider* slot to a `ZProjectileImpactEffectSourcesProvider`
   entity. They also place one or more **GPU** `ZParticleEmitterEntity` emitters and point each
   emitter's *Sources Provider* property at that same provider entity.
2. **Init.** When the level loads, each GPU emitter's `PostInitMainThread` runs and — because
   `m_sourcesProvider != nullptr` — calls `provider->RegisterNanyaEmitter(this)`. The provider stores
   the emitter's id in `m_nanyaEmitters`. *(A CPU emitter on the same provider would instead call
   `RegisterContext` and take the classic path.)*
3. **Impact.** A projectile collides. Next frame, `ZProjectileEffectManager::FrameUpdate` pulls the hit,
   filters it, resolves the material → impact-effect definition, and calls `TriggerImpactEffects`.
4. **Direction math.** `TriggerImpactEffects` computes `projectileDirection`, `surfaceNormal`,
   `reflection`, and builds a (negated) look-to matrix per direction via `CreateEffectTransform`.
5. **Dispatch.** For each non-null *classic* provider it calls `AddImpactEffect` (queues a source for
   later pull). For each non-null *Nanya* provider it calls `NanyaTriggerSpawn`.
6. **Fire.** `NanyaTriggerSpawn` loops `m_nanyaEmitters`, and for each live emitter calls
   `emitter->Trigger(transform)`.
7. **GPU spawn.** `Trigger` converts the matrix to an `SQuatPos` and calls
   `GetGPUParticleManagerInterface()->TriggerSourceProvidedEmitter(this, &transform)` — the GPU particle
   system spawns the burst **immediately**, at the impact point, oriented along the chosen direction.

---

## 12. How to add a Nanya effect (practical recipe)

**Content author (no code):**
1. Create (or reuse) a `Knt.Effects.ProjectileImpactEffectSourcesProvider` entity — call it the
   *provider*.
2. Create one or more **GPU** particle emitters (`ZParticleEmitterEntity`, the "Nanya" emitter). Set
   each emitter's **Sources Provider** (under *Emission Settings*) to the *provider*.
3. On your `Knt.Effects.ProjectileImpactEffectDefinition`, set the desired **Nanya … Source Provider**
   slot(s) (under *Nanya Source Providers*) to the same *provider*.
4. Make sure the definition is the one selected for the target material (and, if you use
   `ZImpactCriteriaEffectDefinition`, that a criterion resolves to it).

**Pitfalls to avoid** (each maps to a real code path above):
* Don't point a GPU emitter's Sources Provider at a *trace* or *emission* provider — `RegisterNanyaEmitter`
  is a no-op there and the effect will never play (§9).
* Don't expect the *classic* `OnParticlesSpawned` per-particle hooks to run for Nanya emitters — the GPU
  path bypasses them (§6, §9).
* Remember the spawn matrix faces the **negated** direction (§8.1).

**Programmer adding Nanya support to a *new* provider** — implement the pair the impact provider uses:
store `TArray<TEntityRef<ZParticleEmitterEntity>>`, implement `RegisterNanyaEmitter` to push
`pEmitter->GetID()`, implement a `NanyaTriggerSpawn(SMatrixArg)` that loops and calls
`emitter->Trigger(transform)` with an `IsNull()` guard, and add a `CATEGORY("Nanya Source Providers")`
property bank to your definition plus the null-guarded `NanyaTriggerSpawn` calls in your consumer.

---

## 13. Caveats, gotchas & open TODOs

These are real observations from the code, worth knowing before you rely on or modify the system:

* **No deregistration (both paths).** `m_emitterContexts` is documented as *"Contexts are never removed,
  only added"* and the engine has an inline `// TODO: nobody deregisters??` next to
  `RegisterNanyaEmitter`. `m_nanyaEmitters` is likewise never pruned — it just accumulates entries.
  Behavior *"during editing"* (re-init) is explicitly flagged as unknown by the original author.
  Nanya partially mitigates this by storing `TEntityRef` and skipping null refs at fire time; the
  classic side has no such guard beyond an index assert.
* **Stale comment.** `projectile_impact_effect_sources_provider.cpp:16` says `RegisterContext` is
  *"called from `ZParticleEmitterBaseEntity::Init()`"* — it is actually called from
  `PostInitMainThread()` (`particleemitterbaseentity.cpp:213`).
* **Negated direction.** `CreateEffectTransform` negates the supplied direction; the matrix faces the
  opposite way from the vector name at the call site (§8.1).
* **Silent no-op on wrong provider.** Trace/emission providers stub `RegisterNanyaEmitter` to `{}`; a
  GPU emitter wired to one registers into nothing and never fires — with no diagnostic (§9).
* **`UpdateMessageBoard` body not shown here.** It is the property-change handler for every provider
  slot (classic and Nanya), but its implementation is hand-written outside the files surveyed; this
  document does not characterize its internals beyond "re-syncs on provider change."
* **Asymmetry projectiles vs melee.** Projectiles have a *reflected* Nanya direction; close-combat does
  not. Close-combat also has an extra classic-only `m_impactTransformSourcesProvider` with no Nanya
  counterpart.
* **Multiple effects per impact.** `TriggerImpactEffects` has no early-out; if several criteria leaves
  match, each calls it independently, so one impact can spawn many bursts across both paths.

---

## 14. Quick reference — symbols & files

| Symbol | Kind | File | Role |
|---|---|---|---|
| `IParticleEmitterSourcesProvider` | interface | `Glacier\…\runtime\render\entity\iparticleemittersourcesprovider.h` | Declares both `RegisterContext` (classic) and `RegisterNanyaEmitter` (Nanya) |
| `ZParticleEmitterEntity` | class | `Glacier\…\runtime\render\entity\particles\particleemitterentity.h` | The GPU / **"Nanya"** emitter. Owns `Trigger()` |
| `ZParticleEmitterEntity::Trigger` | method | `…\particleemitterentity.cpp:162` | Imperative GPU spawn → `TriggerSourceProvidedEmitter` |
| `ZParticleEmitterEntity::PostInitMainThread` | method | `…\particleemitterentity.cpp:45` | Activation: calls `RegisterNanyaEmitter(this)` |
| `ZParticleEmitterBaseEntity` | class | `Glacier\…\runtime\render\entity\particleemitterbaseentity.h` | The CPU / classic emitter base (no `Trigger`) |
| `ZParticleEmitterBaseEntity::PostInitMainThread` | method | `…\particleemitterbaseentity.cpp:192` | Activation: calls `RegisterContext(source)` |
| `ZProjectileImpactEffectSourcesProvider` | class | `code\src\knt\effects\projectiles\projectile_impact_effect_sources_provider.{h,cpp}` | Implements **both** paths (impact) |
| `…::NanyaTriggerSpawn` | method | `projectile_impact_effect_sources_provider.cpp:47` | Loops `m_nanyaEmitters`, calls `Trigger` |
| `ZProjectileImpactEffectDefinition` | class | `…\projectile_impact_effect_definition.h` | 4 classic + 4 Nanya provider slots |
| `ZProjectileEffectManager::TriggerImpactEffects` | method | `…\projectile_effect_manager.cpp:502` | Fires both banks per impact |
| `CreateEffectTransform` | helper | `…\projectile_effect_manager.cpp:89` | Builds the negated look-to spawn matrix |
| `ZProjectileTraceEffectSourcesProvider` | class | `…\projectile_trace_effect_sources_provider.{h,cpp}` | Classic-only (trace-to-target); Nanya stubbed |
| `ZProjectileEmissionEffectSourcesProvider` | class | `…\projectile_emission_effect_sources_provider.{h,cpp}` | Classic-only (continuous); Nanya stubbed |
| `ZCloseCombatImpactEffectSourcesProvider` | class | `code\src\knt\gameplayworld.logic\entities\effects\closecombat_impacteffectsourcesprovider.{h,cpp}` | Melee twin; implements both paths |
| `ZOutputPropagatorSystem_CloseCombatImpactEffects::TryAddEffect` | method | `…\systems\output_propagation\outputpropagatorsystem_closecombatimpacteffects.cpp:64` | Melee consumer; fires both banks |

---

## 15. Appendix — Glacier reflection markers seen in the snippets

The code above contains Glacier-specific macros/markers that are **not** plain C++ — they are consumed
by the engine's property/reflection preprocessor. Quick glossary so the snippets read cleanly:

| Token | Meaning |
|---|---|
| `PROPERTY(...)` | Declares an editor-exposed property with metadata (`CATEGORY`, `DISPLAYNAME`, `HELPTEXT`, `INIT()`, `CONSTAFTERSTART`, `DESIGNONLY`, `CHANGEHANDLER`, …) |
| `REGISTERENTITY(T)` / `REGISTERCLASS` | Registers an entity/interface type with the reflection system |
| `PROPERTYNAME_STR("name", 0xHASH)` | Generated property record: string name + hashed id (in `*.properties.cpp`) |
| `TInterfaceRef<T>` / `TEntityRef<T>` | Smart references to an interface / entity (entity refs resolve by id and can become null) |
| `SMatrix` / `SMatrixArg` / `SQuatPos` / `float4` | Glacier math types (matrix, by-value matrix arg, quaternion+position, SIMD vector) |
| `___RUNTIME_RENDER_API` | DLL import/export decoration for the render module |
| `GPW_ASSERT` / `GPW_ASSERT_TRACE` | Gameplay-world assert macros (compiled out in release) |
| `CONSTAFTERSTART` | Property is immutable after the entity starts |

Naming conventions on display: classes are `Z`-prefixed (`ZParticleEmitterEntity`), interfaces are
`I`-prefixed (`IParticleEmitterSourcesProvider`), structs are `S`-prefixed (`SParticle`,
`SProjectileHitQueryResult`), enums are `E`-prefixed, and members use the `m_` prefix.

---

*End of document.*
