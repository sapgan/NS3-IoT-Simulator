import xml.etree.ElementTree as ET
import pyarrow.parquet as pq
from iotlab.study import export,interval,summarize

def test_export(tmp_path):
    rows=[dict(case="a&b",ok=False),dict(case="a&b",ok=True,auth_ms=2.),
          dict(case="a&b",ok=True,auth_ms=4.)]
    export(rows,tmp_path)
    assert pq.read_table(tmp_path/"runs.parquet").num_rows==3
    assert summarize(rows)[0]==dict(case="a&b",n=2,failed=1,metric="auth_ms",mean=3.,low=2.,high=4.)
    assert interval([4])==(None,None)
    ET.parse(tmp_path/"latency.svg")
