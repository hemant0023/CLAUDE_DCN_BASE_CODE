// Checks a certificate or key text before it is sent.
const MAX = 5990; // the device stores 6000 characters

/** "" when the text is a complete PEM block of this kind: "CERTIFICATE" or "PRIVATE KEY". */
export const pemProblem = (text, kind) => {
  const [, type, inside] = /-----BEGIN ([A-Z0-9 ]+)-----([\s\S]+?)-----END \1-----/.exec(text) || [];
  if (!type) return "This is not a complete PEM block (BEGIN to END)";
  if (!type.endsWith(kind)) return `This is a ${type.toLowerCase()}, not a ${kind.toLowerCase()}`;
  if (/ENCRYPTED/.test(type + inside)) return "The device cannot open a key that is protected by a password";
  if (!/^[A-Za-z0-9+/=\s]+$/.test(inside)) return "The text inside the PEM block is damaged";
  return text.trim().length > MAX ? "This is larger than the 6000 characters the device can store" : "";
};
