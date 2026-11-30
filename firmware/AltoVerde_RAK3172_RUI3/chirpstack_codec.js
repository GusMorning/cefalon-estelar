// ChirpStack v4 decoder for Alto Verde RAK3172 payload v1, FPort 10.
// Payload: [version, nodeId, role, valueHi, valueLo, seqHi, seqLo].
function decodeUplink(input) {
  const b = input.bytes || [];
  if (b.length !== 7) {
    return { errors: ["Payload Alto Verde debe tener 7 bytes"] };
  }

  const version = b[0];
  const nodeId = b[1];
  const role = b[2];
  const rawValue = (b[3] << 8) | b[4];
  const sequence = (b[5] << 8) | b[6];
  const definitions = {
    1: { name: "nivel_embalse", unit: "%", scale: 100 },
    2: { name: "nivel_aguas_abajo", unit: "cm", scale: 1 },
    3: { name: "caudal_entrada", unit: "m3/s", scale: 100 },
    4: { name: "compuerta_virtual", unit: "%", scale: 100 },
    5: { name: "nivel_embalse_redundante", unit: "%", scale: 100 }
  };

  if (version !== 1) return { errors: ["Versión de payload no soportada"] };
  if (nodeId < 1 || nodeId > 5 || !definitions[role]) {
    return { errors: ["Nodo o rol fuera del perfil Alto Verde"] };
  }

  const field = definitions[role];
  const data = {
    payload_version: version,
    node_id: nodeId,
    role: field.name,
    value: rawValue / field.scale,
    unit: field.unit,
    sequence: sequence,
    synthetic: true
  };
  if (role === 4) data.actuator_is_virtual = true;

  return { data: data };
}
