from flask import Flask, request, jsonify, send_from_directory
from pathlib import Path
import math

ROOT = Path(__file__).resolve().parent.parent
FRONTEND = ROOT / "frontend"
app = Flask(__name__, static_folder=str(FRONTEND), static_url_path="")

HOURS = 24
MAX_SEARCH_HOUR = 200

TEMPERATURE = [35,34,32,30,28,27,26,25,24,23,22,21,20,19,19,20,22,24,27,30,32,34,35,36]
HUMIDITY    = [70,65,60,55,50,48,45,45,45,42,40,38,35,35,36,38,40,42,45,50,55,60,65,70]

def profile_hour(relative_hour):
    return (14 + relative_hour) % HOURS

def time_label(relative_hour):
    total_minutes = (14 * 60 + relative_hour * 60) % (24 * 60)
    hour = total_minutes // 60
    minute = total_minutes % 60
    suffix = "PM" if hour >= 12 else "AM"
    hour12 = hour % 12 or 12
    return f"{hour12}:{minute:02d} {suffix}"

def env_at(relative_hour, temperature, humidity):
    # Hour 0 is 2 PM; the user-provided 24-hour profile repeats daily.
    idx = relative_hour % HOURS
    return temperature[idx], humidity[idx]

def hourly_intensity(temp, humidity, base):
    tf = 1.0 + max(0.0, temp - 20.0) * 0.015
    hf = 1.0 + max(0.0, humidity - 40.0) * 0.004
    return base * tf * hf

def estimate_water(job, start, base, temperature, humidity):
    total = 0.0
    hourly = []
    for h in range(start, start + job["duration"]):
        temp, rh = env_at(h, temperature, humidity)
        intensity = hourly_intensity(temp, rh, base)
        water = job["powerKW"] * intensity
        total += water
        hourly.append({
            "hour": h, "time": time_label(h), "temperature": temp,
            "humidity": rh, "intensity": intensity, "water": water
        })
    return total, hourly

def overlaps(start, finish, occupied):
    return any(start < end and finish > begin for begin, end in occupied)

def run_fcfs(jobs, base, temperature, humidity):
    ordered = sorted(jobs, key=lambda j: (j["arrival"], j["id"]))
    result = {"name": "FCFS", "entries": [], "energy": 0.0,
              "water": 0.0, "makespan": 0, "violations": 0}
    current = 0
    for job in ordered:
        start = max(current, job["arrival"])
        finish = start + job["duration"]
        energy = job["powerKW"] * job["duration"]
        water, hourly = estimate_water(job, start, base, temperature, humidity)
        missed = finish > job["deadline"]
        result["entries"].append({
            "id": job["id"], "name": job["name"], "type": job["type"],
            "start": start, "finish": finish, "startLabel": time_label(start),
            "finishLabel": time_label(finish), "energy": energy, "water": water,
            "missed": missed, "hourly": hourly
        })
        result["energy"] += energy
        result["water"] += water
        result["makespan"] = max(result["makespan"], finish)
        result["violations"] += int(missed)
        current = finish
    return result

def earliest_free(earliest, duration, occupied):
    for start in range(earliest, MAX_SEARCH_HOUR + 1):
        if not overlaps(start, start + duration, occupied):
            return start
    return None

def run_aquasched(jobs, base, temperature, humidity):
    ordered = sorted(jobs, key=lambda j: (
        j["deadline"], -j["priority"], j["arrival"], j["id"]
    ))
    result = {"name": "AquaSched", "entries": [], "energy": 0.0,
              "water": 0.0, "makespan": 0, "violations": 0}
    occupied = []
    for job in ordered:
        best_start = None
        min_water = float("inf")
        latest = job["deadline"] - job["duration"]
        for candidate in range(job["arrival"], latest + 1):
            finish = candidate + job["duration"]
            if overlaps(candidate, finish, occupied):
                continue
            water, _ = estimate_water(job, candidate, base, temperature, humidity)
            if water < min_water - 1e-9:
                min_water, best_start = water, candidate
            elif abs(water - min_water) <= 1e-9 and (
                best_start is None or candidate < best_start
            ):
                best_start = candidate
        if best_start is None:
            best_start = earliest_free(job["arrival"], job["duration"], occupied)
        if best_start is None:
            continue
        finish = best_start + job["duration"]
        energy = job["powerKW"] * job["duration"]
        water, hourly = estimate_water(job, best_start, base, temperature, humidity)
        missed = finish > job["deadline"]
        occupied.append((best_start, finish))
        result["entries"].append({
            "id": job["id"], "name": job["name"], "type": job["type"],
            "start": best_start, "finish": finish, "startLabel": time_label(best_start),
            "finishLabel": time_label(finish), "energy": energy, "water": water,
            "missed": missed, "hourly": hourly
        })
        result["energy"] += energy
        result["water"] += water
        result["makespan"] = max(result["makespan"], finish)
        result["violations"] += int(missed)
    result["entries"].sort(key=lambda e: (e["start"], e["id"]))
    return result

@app.get("/")
def index():
    return send_from_directory(FRONTEND, "index.html")

@app.post("/api/simulate")
def simulate():
    data = request.get_json(force=True)
    try:
        base = float(data.get("baseIntensity", 1))
        jobs_in = data.get("jobs", [])
        temperature = data.get("temperature", TEMPERATURE)
        humidity = data.get("humidity", HUMIDITY)
        if not isinstance(temperature, list) or not isinstance(humidity, list) or len(temperature) != 24 or len(humidity) != 24:
            raise ValueError("Enter exactly 24 hourly temperature and humidity values.")
        temperature = [float(v) for v in temperature]
        humidity = [float(v) for v in humidity]
        if any(not math.isfinite(v) or not -20 <= v <= 60 for v in temperature):
            raise ValueError("Temperature values must be between -20 and 60 °C.")
        if any(not math.isfinite(v) or not 0 <= v <= 100 for v in humidity):
            raise ValueError("Humidity values must be between 0 and 100%.")
        if not 0.01 <= base <= 10:
            raise ValueError("Base intensity must be between 0.01 and 10 L/kWh.")
        if not 1 <= len(jobs_in) <= 20:
            raise ValueError("Enter between 1 and 20 jobs.")
        jobs = []
        for i, raw in enumerate(jobs_in, 1):
            name = str(raw.get("name", "")).strip()
            typ = str(raw.get("type", "Training"))
            arrival = int(raw["arrival"])
            duration = int(raw["duration"])
            deadline = int(raw["deadline"])
            priority = int(raw["priority"])
            power = float(raw["powerKW"])
            if not name or len(name) > 30:
                raise ValueError(f"Job {i}: name is required (maximum 30 characters).")
            if typ not in ("Training", "Inference", "Batch"):
                raise ValueError(f"Job {i}: select a valid workload type.")
            if not 0 <= arrival <= 48 or not 1 <= duration <= 24:
                raise ValueError(f"Job {i}: arrival must be 0–48 and duration 1–24.")
            if not 0 <= deadline <= 72 or not 1 <= priority <= 5:
                raise ValueError(f"Job {i}: deadline must be 0–72 and priority 1–5.")
            if not math.isfinite(power) or not 0.1 <= power <= 10000:
                raise ValueError(f"Job {i}: power must be 0.1–10000 kW.")
            jobs.append({"id": i, "name": name, "type": typ, "arrival": arrival,
                         "duration": duration, "deadline": deadline,
                         "priority": priority, "powerKW": power})
        fcfs = run_fcfs(jobs, base, temperature, humidity)
        aqua = run_aquasched(jobs, base, temperature, humidity)
        reduction = ((fcfs["water"] - aqua["water"]) / fcfs["water"] * 100
                     if fcfs["water"] > 0 else None)
        return jsonify({
            "jobs": jobs, "fcfs": fcfs, "aqua": aqua,
            "reduction": reduction,
            "environment": [{"hour": h, "time": time_label(h),
                             "temperature": temperature[h], "humidity": humidity[h],
                             "intensity": hourly_intensity(temperature[h], humidity[h], base)}
                            for h in range(24)],
            "modelNote": "Water values are estimates from an illustrative model, not measured data."
        })
    except (KeyError, TypeError, ValueError) as exc:
        return jsonify({"error": str(exc)}), 400

if __name__ == "__main__":
    app.run(host="127.0.0.1", port=5000, debug=True)
