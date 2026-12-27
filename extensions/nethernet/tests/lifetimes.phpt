--TEST--
Objects may be dropped, and the script may end, in any order and with sessions open
--EXTENSIONS--
nethernet
--FILE--
<?php
$runtime = new BetterAltay\Nethernet\Runtime();
$kept = [];
$runtime->spawn(function () use ($runtime, &$kept) {
    $listener = $runtime->listen(['endpoint' => '127.0.0.1:0', 'sessionAddress' => '127.0.0.1:0',
                                  'downloadServiceKeys' => false,
                                  'filter' => fn(BetterAltay\Nethernet\JoinRequest $join) => $join->networkId !== 'refused']);
    $address = $listener->endpointAddress();
    try {
        $runtime->dial($address, ['networkId' => 'refused']);
    } catch (BetterAltay\Nethernet\NethernetException $exception) {
        echo "refused: ", $exception->getMessage() !== '' ? 'yes' : 'no', "\n";
    }
    $dropped = $runtime->dial($address);
    $accepted = $listener->accept();
    unset($dropped);
    var_dump($accepted->receive());
    $kept[] = $runtime->dial($address);
    $kept[] = $listener->accept();
    $kept[] = $listener;
    $kept[0]->send('never read');
    $runtime->stop();
});
$runtime->run();
try {
    $kept[0]->receive();
} catch (Error $error) {
    echo get_class($error), "\n";
}
unset($runtime);
var_dump($kept[1]->isOpen(), $kept[2]->isClosed());
try {
    $kept[0]->send('late');
} catch (BetterAltay\Nethernet\NethernetException $exception) {
    echo $exception->getMessage(), "\n";
}
echo "done\n";
?>
--EXPECT--
refused: yes
NULL
Error
bool(false)
bool(true)
Network: closed
done
