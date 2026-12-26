namespace UFeel.Core.Tests;

public class RuleSetTests
{
    private static readonly string[] ExpectedErrors = { "condition", "action", "condition" };

    private readonly RuleSet rules = new();
    private int runs;

    [Fact]
    public void AOneTimeRuleRunsOnceItsConditionHolds()
    {
        bool holds = false;
        rules.Add(() => holds, () => runs++, onlyOnce: true);

        rules.Evaluate();
        Assert.Equal(0, runs);

        holds = true;
        rules.Evaluate();
        rules.Evaluate();
        Assert.Equal(1, runs);
    }

    [Fact]
    public void AContinuousRuleRunsUntilItIsRemoved()
    {
        RuleKey key = rules.Add(() => true, () => runs++, onlyOnce: false);

        rules.Evaluate();
        rules.Evaluate();
        rules.Remove(key);
        rules.Evaluate();

        Assert.Equal(2, runs);
    }

    [Fact]
    public void RemovingAKeyThatWasNeverSetKeepsEveryRule()
    {
        rules.Add(() => true, () => runs++, onlyOnce: false);

        rules.Remove(default);
        rules.Evaluate();

        Assert.Equal(1, runs);
    }

    [Fact]
    public void ARuleRemovedByAnEarlierOneDoesNotRun()
    {
        RuleKey second = default;
        rules.Add(() => true, () => rules.Remove(second), onlyOnce: true);
        second = rules.Add(() => true, () => runs++, onlyOnce: false);

        rules.Evaluate();
        rules.Evaluate();

        Assert.Equal(0, runs);
    }

    [Fact]
    public void ARuleAddedByAnActionRunsFromTheNextEvaluation()
    {
        rules.Add(() => true, () => rules.Add(() => true, () => runs++, onlyOnce: true), onlyOnce: true);

        rules.Evaluate();
        Assert.Equal(0, runs);

        rules.Evaluate();
        Assert.Equal(1, runs);
    }

    [Fact]
    public void ClearingDuringAnEvaluationStopsTheRemainingRules()
    {
        rules.Add(() => true, rules.Clear, onlyOnce: false);
        rules.Add(() => true, () => runs++, onlyOnce: false);

        rules.Evaluate();
        rules.Evaluate();

        Assert.Equal(0, runs);
    }

    [Fact]
    public void ClearingForgetsTheRulesThatNeverRan()
    {
        rules.Add(() => true, () => runs++, onlyOnce: false);

        rules.Clear();
        rules.Evaluate();

        Assert.Equal(0, runs);
    }

    [Fact]
    public void AFailingRuleIsReportedAndTheOthersStillRun()
    {
        List<Exception> errors = new();
        rules.ErrorHandler = errors.Add;
        rules.Add(() => throw new InvalidOperationException("condition"), () => { }, onlyOnce: false);
        rules.Add(() => true, () => throw new InvalidOperationException("action"), onlyOnce: true);
        rules.Add(() => true, () => runs++, onlyOnce: true);

        rules.Evaluate();
        rules.Evaluate();

        Assert.Equal(ExpectedErrors, errors.Select(error => error.Message));
        Assert.Equal(1, runs);
    }

    [Fact]
    public void AFailingRuleThrowsWithoutAnErrorHandler()
    {
        rules.Add(() => true, () => throw new InvalidOperationException("action"), onlyOnce: true);

        Assert.Throws<InvalidOperationException>(rules.Evaluate);
        rules.Evaluate();
    }

    [Fact]
    public void ARuleNeedsAConditionAndAnAction()
    {
        Assert.Throws<ArgumentNullException>(() => rules.Add(null!, () => { }, onlyOnce: true));
        Assert.Throws<ArgumentNullException>(() => rules.Add(() => true, null!, onlyOnce: true));
    }

    [Fact]
    public void KeysAreEqualOnlyForTheSameRule()
    {
        RuleKey first = rules.Add(() => true, () => { }, onlyOnce: true);
        RuleKey second = rules.Add(() => true, () => { }, onlyOnce: true);
        RuleKey copy = first;

        Assert.True(first == copy);
        Assert.True(first != second);
        Assert.True(first.Equals((object)copy));
        Assert.False(first.Equals("rule"));
        Assert.Equal(first.GetHashCode(), copy.GetHashCode());
    }

    [Fact]
    public void ARuleCannotEvaluateItsOwnRules()
    {
        int runs = 0;
        rules.Add(() => true, () => runs++, onlyOnce: false);
        RuleKey nested = rules.Add(() => true, rules.Evaluate, onlyOnce: false);

        Assert.Throws<InvalidOperationException>(rules.Evaluate);

        rules.Remove(nested);
        rules.Evaluate();
        Assert.Equal(2, runs);
    }
}
