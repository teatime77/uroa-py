// ============================================================================
// Where each graph-schema bundle lives under public/ (browser + build/cli).
// Physics sims: public/engines/physics/<id>/
// Others:       public/wgsl/<id>/
// ============================================================================

export const PHYSICS_ENGINE_SCHEMA_IDS = [
    "ball",
    "bec",
    "cfd_simple",
    "collision",
    "hydrogen_orbital",
    "em_fem",
    "fem_cg",
    "fem_cg2",
    "ising",
    "life",
    "md",
    "surface",
    "thermal_fem",
    "vector_field",
] as const;

const PHYSICS_SET = new Set<string>(PHYSICS_ENGINE_SCHEMA_IDS);

export function isPhysicsEngineSchema(schemaName: string): boolean {
    return PHYSICS_SET.has(schemaName);
}

/** public/webgpu内のschema資産を、diagramのURLに依存せず取得する。 */
export function simulationAssetBaseUrl(schemaName: string): string {
    return isPhysicsEngineSchema(schemaName)
        ? `/webgpu/engines/physics/${schemaName}`
        : `/webgpu/wgsl/${schemaName}`;
}
