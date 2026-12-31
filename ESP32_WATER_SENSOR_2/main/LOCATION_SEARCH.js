const locationCache = new Map();


export const clearLocationCache = () => locationCache.clear();



const fetchWithTimeout = async (url, options = {}, timeoutMs = 4000) => {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeoutMs);
  try {
    const res = await fetch(url, { ...options, signal: controller.signal });
    clearTimeout(timer);
    return res;
  } catch (err) {
    clearTimeout(timer);
    throw err;
  }
};



const getBrowserCoordinates = () => {

  return new Promise((resolve, reject) => {
    if (typeof window === 'undefined' || !navigator.geolocation) {
      return reject(new Error('Geolocation is not supported by your browser.'));
    }
   
    navigator.geolocation.getCurrentPosition(
      (position) => resolve({
        latitude: Number(position.coords.latitude.toFixed(6)),
        longitude: Number(position.coords.longitude.toFixed(6)),
        accuracy: Math.round(position.coords.accuracy),
      }),
      (error) => {
        const messages = {
          [error.PERMISSION_DENIED]: 'Location access was denied.',
          [error.POSITION_UNAVAILABLE]: 'Location information is currently unavailable.',
          [error.TIMEOUT]: 'Location request timed out.',
        };
        reject(new Error(messages[error.code] || 'Unable to retrieve location.'));
      },
      { enableHighAccuracy: true, timeout: 10000, maximumAge: 0 }
    );
  });

};


const reverseGeocodeOSM = async (coords) => {
    
  const url = `https://nominatim.openstreetmap.org/reverse?format=json&lat=${coords.latitude}&lon=${coords.longitude}`;
  const res = await fetchWithTimeout(url, { headers: { 'Accept-Language': 'en', 'User-Agent': 'LovibondWaterApp/1.0' } }, 8000);
  if (!res.ok) throw new Error(`OSM error: ${res.status}`);
  const data = await res.json();
  const addr = data.address || {};
  const city = addr.city || addr.town || addr.village || addr.suburb || addr.municipality || '';
  const district = addr.county || addr.state_district || '';
  const state = addr.state || '';
  const country = addr.country || '';
  const neighbourhood = addr.neighbourhood || addr.suburb || addr.quarter || '';
  const parts = [addr.road, neighbourhood, city, district, state].filter(Boolean);
  return {
    ...coords,
    formattedAddress: parts.concat(country).join(', ') || data.display_name || `${coords.latitude}, ${coords.longitude}`,
    shortAddress: parts.length > 0 ? parts.join(', ') : `${coords.latitude}, ${coords.longitude}`,
    city, district, state, country,
    postalCode: addr.postcode || '',
    source: 'OpenStreetMap',
  };
};

const reverseGeocodeBigDataCloud = async (coords) => {
  const url = `https://api.bigdatacloud.net/data/reverse-geocode-client?latitude=${coords.latitude}&longitude=${coords.longitude}&localityLanguage=en`;
  const res = await fetchWithTimeout(url, {}, 4000);
  if (!res.ok) throw new Error(`BigDataCloud error: ${res.status}`);
  const data = await res.json();
  const city = data.city || data.locality || '';
  const state = data.principalSubdivision || '';
  const country = data.countryName || '';
  const district = data.localityInfo?.administrative?.[2]?.name || '';
  const parts = [city, district, state].filter(Boolean);
  return {
    ...coords,
    formattedAddress: [data.locality, city, state, country].filter(Boolean).join(', ') || `${coords.latitude}, ${coords.longitude}`,
    shortAddress: parts.length > 0 ? parts.join(', ') : `${coords.latitude}, ${coords.longitude}`,
    city, district, state, country,
    postalCode: data.postcode || '',
    source: 'BigDataCloud',
  };
};

export const getExactLocation = async () => {
  // Step 1: Get GPS coordinates from browser
  let coords;
  try {
    coords = await getBrowserCoordinates();
  } catch (err) {
    console.warn('[location] GPS unavailable:', err.message);
    return { latitude: 0, longitude: 0, accuracy: 0, formattedAddress: 'Location unavailable', shortAddress: 'Location unavailable', city: '', district: '', state: '', country: '', postalCode: '', source: 'GPS_BLOCKED' };
  }

  const cacheKey = `${coords.latitude},${coords.longitude}`;
  if (locationCache.has(cacheKey)) return locationCache.get(cacheKey);

  // Step 2: Reverse geocode with OpenStreetMap
  try {
    const result = await reverseGeocodeOSM(coords);
    locationCache.set(cacheKey, result);
    return result;
  } catch (osmErr) {
    console.warn('[location] OSM failed, trying BigDataCloud:', osmErr.message);
  }

  // Step 3: Fallback to BigDataCloud
  try {
    const result = await reverseGeocodeBigDataCloud(coords);
    locationCache.set(cacheKey, result);
    return result;
  } catch (bdcErr) {
    console.warn('[location] BigDataCloud failed:', bdcErr.message);
  }

  // Step 4: Return raw coordinates
  return {
    ...coords,
    formattedAddress: `Lat: ${coords.latitude}, Lng: ${coords.longitude}`,
    shortAddress: `${coords.latitude}, ${coords.longitude}`,
    city: '', district: '', state: '', country: '', postalCode: '',
    source: 'GPS_RAW',
  };
};
