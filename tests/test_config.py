import pytest
from iotlab.config import Case,load

def test_inputs():
    assert "--attach=5:7" in load("scenarios/smart-home.yaml").command()
    assert load("scenarios/industrial.json").radio=="lte"
    assert load("scenarios/smart-city.yaml").extra==8

@pytest.mark.parametrize("bad", [{"extra":49},{"extra":"4"},{"attachments":{"7":3}},{"fixture":"lifecycle"},{"run":"shell"},{"block_ms":2,"mean_block_ms":1}])
def test_invalid(bad):
    with pytest.raises(ValueError):
        Case(scenario="network-evolve",**bad)
