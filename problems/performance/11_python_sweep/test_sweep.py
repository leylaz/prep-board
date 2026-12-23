import math
from pathlib import Path

import pytest

import sweep

SAMPLE = Path(__file__).parent / "sample_data"


# ---- parse_stats_file ---------------------------------------------------------

def write(tmp_path: Path, text: str) -> Path:
    p = tmp_path / "x.stats"
    p.write_text(text)
    return p


def test_parse_numbers_and_strings(tmp_path):
    stats = sweep.parse_stats_file(write(tmp_path, "cycles=123\nipc=1.25\nbenchmark=gcc\n"))
    assert stats == {"cycles": 123, "ipc": 1.25, "benchmark": "gcc"}
    assert isinstance(stats["cycles"], int)
    assert isinstance(stats["ipc"], float)


def test_parse_ignores_comments_blanks_and_whitespace(tmp_path):
    text = "# header comment\n\n   \n  instructions   =   100000000  \n# cycles = 5\nconfig = rob_256\n"
    assert sweep.parse_stats_file(write(tmp_path, text)) == {"instructions": 100000000, "config": "rob_256"}


def test_parse_scientific_notation_and_negative(tmp_path):
    stats = sweep.parse_stats_file(write(tmp_path, "energy_j=1.5e-3\ndelta=-4\n"))
    assert stats["energy_j"] == pytest.approx(1.5e-3)
    assert stats["delta"] == -4


def test_parse_value_may_contain_equals(tmp_path):
    stats = sweep.parse_stats_file(write(tmp_path, "cmdline=sim --rob=512\n"))
    assert stats == {"cmdline": "sim --rob=512"}


@pytest.mark.parametrize("bad", ["no_equals_sign\n", "=42\n", "   = 1\n"])
def test_parse_rejects_malformed_lines(tmp_path, bad):
    with pytest.raises(ValueError):
        sweep.parse_stats_file(write(tmp_path, "ipc=1.0\n" + bad))


def test_parse_sample_file():
    stats = sweep.parse_stats_file(SAMPLE / "rob_256" / "mcf.stats")
    assert stats["benchmark"] == "mcf"
    assert stats["rob_size"] == 256
    assert stats["ipc"] == pytest.approx(0.61)
    assert stats["instructions"] == 100_000_000


# ---- load_sweep / speedups ----------------------------------------------------

def test_load_sweep_sample():
    data = sweep.load_sweep(SAMPLE)
    assert set(data) == {"rob_128", "rob_256", "rob_512"}
    for per_bench in data.values():
        assert set(per_bench) == {"mcf", "gcc", "xz"}
    assert data["rob_512"]["gcc"]["rob_size"] == 512


def test_speedups_against_baseline():
    s = sweep.speedups(sweep.load_sweep(SAMPLE), baseline="rob_256")
    assert s["rob_256"] == pytest.approx({"mcf": 1.0, "gcc": 1.0, "xz": 1.0})
    assert s["rob_512"]["mcf"] == pytest.approx(0.68 / 0.61, rel=1e-3)
    assert s["rob_128"]["xz"] == pytest.approx(1.61 / 1.74, rel=1e-3)


# ---- geomean ------------------------------------------------------------------

def test_geomean_basic():
    assert sweep.geomean([1.0, 4.0]) == pytest.approx(2.0)
    assert sweep.geomean([2.0, 8.0, 4.0]) == pytest.approx(4.0)
    assert sweep.geomean([1.07]) == pytest.approx(1.07)


def test_geomean_of_reciprocals_is_reciprocal():
    xs = [1.12, 0.93, 1.41, 1.02]
    assert sweep.geomean([1 / x for x in xs]) == pytest.approx(1 / sweep.geomean(xs))


def test_geomean_many_values_no_overflow():
    # A naive product overflows a float here. Use logs.
    assert sweep.geomean([1e300] * 10) == pytest.approx(1e300)
    assert math.isfinite(sweep.geomean([1e-300] * 10))


@pytest.mark.parametrize("bad", [[], [1.0, 0.0], [1.0, -2.0]])
def test_geomean_rejects_bad_input(bad):
    with pytest.raises(ValueError):
        sweep.geomean(bad)
