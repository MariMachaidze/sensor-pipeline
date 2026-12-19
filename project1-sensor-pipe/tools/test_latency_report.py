"""Day 2 step 13: tests for latency_report.py. Run: python3 -m pytest tools -v

pytest runs every function whose name starts with test_. A test passes if no `assert` fails.
"""
import pathlib
import random

import pytest

import latency_report as lr


def test_percentiles_of_1_to_100():
    values = list(range(1, 101))            # 1, 2, ... 100: the k-th smallest is k
    assert lr.percentile(values, 50) == 50
    assert lr.percentile(values, 95) == 95
    assert lr.percentile(values, 99) == 99
    assert lr.percentile(values, 100) == 100


def test_order_does_not_matter_and_the_list_is_not_changed():
    values = [30, 10, 20]
    assert lr.percentile(values, 50) == 20
    assert values == [30, 10, 20]


def test_a_short_list_rounds_the_rank_up():
    # 3 values: p50 -> rank 1.5, rounded up to 2 (the middle one); p99 -> rank 2.97 -> 3 (the largest)
    assert lr.percentile([5, 1, 3], 50) == 3
    assert lr.percentile([5, 1, 3], 99) == 5


def test_bad_input_is_refused():
    with pytest.raises(ValueError):
        lr.percentile([], 50)
    with pytest.raises(ValueError):
        lr.percentile([1, 2], 0)


def test_matches_numpy_on_a_thousand_random_delays():
    np = pytest.importorskip('numpy')        # skip (don't fail) if numpy is not installed
    dice = random.Random(7)                  # same "random" numbers every run
    delays = [dice.lognormvariate(6, 1) for _ in range(1000)]
    for p in (1, 7, 50, 95, 99, 100):
        assert lr.percentile(delays, p) == np.percentile(delays, p, method='inverted_cdf')


def test_reads_only_our_csv_files(tmp_path):
    # tmp_path: pytest gives this test its own fresh, empty folder
    (tmp_path / 'zerocopy_1024.csv').write_text('number,delay_us\n1,30.5\n2,10\n')
    (tmp_path / 'notes.csv').write_text('anything\n1\n')
    assert lr.read_runs(tmp_path) == {('zerocopy', 1024): [(1, 30.5), (2, 10.0)]}


def test_a_wrong_number_is_reported(tmp_path):
    (tmp_path / 'zerocopy_1024.csv').write_text('number,delay_us\n1,30\n2,10\n')
    runs = lr.read_runs(tmp_path)
    assert lr.check_against_cpp(runs, {('zerocopy', 1024): (20.0, 30.0)}) == []      # average 20, worst 30
    assert len(lr.check_against_cpp(runs, {('zerocopy', 1024): (25.0, 30.0)})) == 1  # wrong average


STEP10 = pathlib.Path(__file__).resolve().parent.parent / 'results' / 'latency'


@pytest.mark.skipif(not (STEP10 / 'results.txt').exists(), reason='run step 10 first')
def test_matches_the_cpp_numbers_from_step_10():
    # The plan's check: two different programs (C++ in step 10, Python here) agree on the raw data.
    runs = lr.read_runs(STEP10)
    assert len(runs) == 15
    assert lr.check_against_cpp(runs, lr.read_cpp_results(STEP10 / 'results.txt')) == []
